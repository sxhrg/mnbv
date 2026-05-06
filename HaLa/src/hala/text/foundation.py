"""Foundation-freeze objects and text-intake governance for HaLa text."""

from __future__ import annotations

import json
import csv
import math
import re
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple
from xml.etree import ElementTree

from hala._paths import hala_project_root, hala_resolve_path, hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet


TEXT_FOUNDATION_PACKET = "P1-TEXT-FOUNDATION-001"
TEXT_FOUNDATION_STAGE = "foundation_freeze"
TEXT_FOUNDATION_VERSION = "text.foundation.v1"
TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND = "workspace_entry"
TEXT_FOUNDATION_WORKSPACE_ENTRY_ID = "workspace_entry.text_foundation"

_TEXT_PUBLIC_OPERATIONS = (
    "text_intake_report",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set",
    "text_acceptance_evaluation",
    "workspace_entry",
)

_TEXT_FOUNDATION_PACKET_ACCEPTANCE_CASE_IDS = (
    "txt_research_review_utf8",
    "txt_research_review_latin1",
    "csv_enterprise_knowledge_cp1252_rows",
    "jsonl_paper_sections_utf16_stream",
)

_TEXT_FOUNDATION_PACKET_ACCEPTANCE_GATE_IDS = (
    "gate.text.public_case_pass_ratio",
    "gate.text.public_encoding_variants",
    "gate.text.decoded_character_ratio",
    "gate.text.control_code_residue",
    "gate.text.term_fields",
    "gate.text.relation_fields",
    "gate.text.task_sheet_fields",
    "gate.text.bytes_per_character",
    "gate.text.metadata_overhead",
)

_CP1252_SPECIALS = {
    0x80,
    0x82,
    0x83,
    0x84,
    0x85,
    0x86,
    0x87,
    0x88,
    0x89,
    0x8A,
    0x8B,
    0x8C,
    0x8E,
    0x91,
    0x92,
    0x93,
    0x94,
    0x95,
    0x96,
    0x97,
    0x98,
    0x99,
    0x9A,
    0x9B,
    0x9C,
    0x9E,
    0x9F,
}

_TEXT_LEXICAL_PUNCTUATION = frozenset(".,;:!?()[]{}\"")


class TextFormatKind(str, Enum):
    UNKNOWN = "unknown"
    TXT = "txt"
    CSV = "csv"
    JSONL = "jsonl"
    XML = "xml"
    JATS = "jats"
    TEI = "tei"


class TextEncodingKind(str, Enum):
    UNKNOWN = "unknown"
    ASCII = "ascii"
    UTF8 = "utf-8"
    UTF8_BOM = "utf-8-sig"
    UTF16_LE = "utf-16-le"
    UTF16_BE = "utf-16-be"
    LATIN1 = "latin-1"
    CP1252 = "cp1252"


class TextLexicalTokenKind(str, Enum):
    UNKNOWN = "unknown"
    WORD = "word"
    NUMBER = "number"
    PUNCTUATION = "punctuation"
    SYMBOL = "symbol"
    SEPARATOR = "separator"


class TextSubwordPieceKind(str, Enum):
    UNKNOWN = "unknown"
    WHOLE = "whole"
    PREFIX = "prefix"
    INFIX = "infix"
    SUFFIX = "suffix"
    NUMBER = "number"
    FALLBACK = "fallback"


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


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": "text",
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": payload.to_dict(),
    }


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-text", "assets")


def _resolve_asset_path(path: str) -> Path:
    return hala_resolve_path(__file__, path)


def _diagnostic_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    records = []
    for item in items:
        severity = DiagnosticSeverity(str(item.get("severity", "info")))
        records.append(
            DiagnosticRecord(
                code=str(item.get("code", "HALA_TEXT_INFO")),
                severity=severity,
                message=str(item.get("message", "")),
                context=dict(item.get("context", {})),
            )
        )
    return tuple(records)


def _format_kind(value: str) -> TextFormatKind:
    try:
        return TextFormatKind(str(value))
    except ValueError:
        return TextFormatKind.UNKNOWN


def _encoding_kind(value: str) -> TextEncodingKind:
    normalized = _normalize_encoding_label(value)
    try:
        return TextEncodingKind(normalized)
    except ValueError:
        return TextEncodingKind.UNKNOWN


def _normalize_encoding_label(value: Any) -> str:
    normalized = str(value).strip().lower().replace("_", "-")
    aliases = {
        "us-ascii": "ascii",
        "utf8": "utf-8",
        "utf8-sig": "utf-8-sig",
        "utf-8-bom": "utf-8-sig",
        "utf16": "utf-16",
        "utf16le": "utf-16-le",
        "utf-16le": "utf-16-le",
        "utf16be": "utf-16-be",
        "utf-16be": "utf-16-be",
        "latin1": "latin-1",
        "iso-8859-1": "latin-1",
        "windows-1252": "cp1252",
    }
    return aliases.get(normalized, normalized)


def _commitment_level(value: str) -> TextCommitmentLevel:
    lowered = str(value).strip().lower()
    if lowered in {"public", "public_mainline"}:
        return TextCommitmentLevel.PUBLIC_MAINLINE
    return TextCommitmentLevel.INTERNAL_VALIDATION


def _gate_dimension(value: str) -> TextGateDimension:
    lowered = str(value).strip().lower()
    if lowered in {"parsing_correctness", "parsing"}:
        return TextGateDimension.PARSING_CORRECTNESS
    if lowered in {"retrieval_and_extraction", "retrieval_and_extraction_effect", "retrieval"}:
        return TextGateDimension.RETRIEVAL_AND_EXTRACTION
    return TextGateDimension.THROUGHPUT_AND_MEMORY


def _threshold_comparator(metric_id: str, values: Sequence[str]) -> str:
    if values:
        return "contains_all"
    if metric_id.startswith("max_"):
        return "<="
    return ">="


def _threshold_unit(metric_id: str, values: Sequence[str]) -> str:
    if values:
        return "set"
    if "ratio" in metric_id or "completion" in metric_id:
        return "ratio"
    return "count"


@dataclass(frozen=True)
class TextEncodingProbe:
    encoding: TextEncodingKind
    confidence: float
    has_bom: bool
    valid_utf8: bool
    null_byte_ratio: float
    lead_byte_ratio: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextIntakeReport:
    version_tag: str
    document_id: str
    asset_path: str
    format_kind: TextFormatKind
    source_encoding: TextEncodingKind
    normalized_encoding: TextEncodingKind
    declared_encoding: str
    byte_count: int
    character_count: int
    line_count: int
    record_count: int
    content_hash_fnv1a: int
    repair_count: int
    structure_profile: str
    metadata_fields: Tuple[str, ...]
    metadata_declarations: Mapping[str, Any]
    normalization_actions: Tuple[str, ...]
    workspace_object_kind: str
    workflow_lane: str
    project_space_family: str
    integration_targets: Tuple[str, ...]
    normalized_text: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("text_intake_report", self.version_tag, self)


@dataclass(frozen=True)
class TextCorpusCatalogEntry:
    corpus_id: str
    display_name: str
    asset_path: str
    format_kind: TextFormatKind
    encoding: TextEncodingKind
    commitment: TextCommitmentLevel
    language_hint: str
    scenario: str
    source_type: str
    workspace_object_kind: str
    workflow_id: str
    acceptance_case_id: str
    project_space_family: str
    workflow_lanes: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    metadata_fields: Tuple[str, ...]
    status: str
    integration_targets: Tuple[str, ...]
    workspace_views: Tuple[str, ...]
    reuse_targets: Tuple[str, ...]
    comparison_group: str
    archive_policy: str
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    version_trace_count: int
    diagnostic_trace_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("text_corpus_catalog_entry", self.version_tag, self)


@dataclass(frozen=True)
class LiteratureParsingTask:
    task_id: str
    title: str
    scenario: str
    primary_role: str
    input_object: str
    output_object: str
    workflow_id: str
    acceptance_case_id: str
    asset_path: str
    workspace_object_kind: str
    commitment: TextCommitmentLevel
    input_corpus_ids: Tuple[str, ...]
    required_outputs: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    scheduler_lane: str
    downstream_workflows: Tuple[str, ...]
    template_ids: Tuple[str, ...]
    required_bridge_ids: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    status: str
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    version_trace_count: int
    diagnostic_trace_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("literature_parsing_task", self.version_tag, self)


@dataclass(frozen=True)
class TermAliasRecord:
    term_id: str
    canonical_name: str
    primary_alias: str
    domain: str
    definition: str
    aliases: Tuple[Mapping[str, Any], ...]
    alias_descriptors: Tuple[Mapping[str, Any], ...]
    workspace_object_kind: str
    provenance: str
    asset_path: str
    revision: str
    owner_workflows: Tuple[str, ...]
    lineage_tags: Tuple[str, ...]
    diagnostic_labels: Tuple[str, ...]
    metadata: Mapping[str, Any]
    status: str
    alias_count: int
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    version_trace_count: int
    diagnostic_trace_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("term_alias_record", self.version_tag, self)


@dataclass(frozen=True)
class EntityRelationSample:
    sample_id: str
    scenario: str
    source_corpus_id: str
    text: str
    head_term_id: str
    tail_term_id: str
    relation_type: str
    evidence_text: str
    asset_path: str
    workspace_object_kind: str
    consumer_workflows: Tuple[str, ...]
    entities: Tuple[Mapping[str, Any], ...]
    relations: Tuple[Mapping[str, Any], ...]
    entity_ids: Tuple[str, ...]
    relation_ids: Tuple[str, ...]
    entity_count: int
    relation_count: int
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    version_trace_count: int
    diagnostic_trace_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("entity_relation_sample", self.version_tag, self)


@dataclass(frozen=True)
class TextLexicalToken:
    ordinal: int
    kind: TextLexicalTokenKind
    byte_offset: int
    byte_length: int
    line: int
    column: int
    rule_id: str
    surface: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextLexicalTrace:
    trace_id: str
    document_id: str
    asset_path: str
    scenario: str
    workflow_lane: str
    benchmark_label: str
    promotion_target: str
    rules_seen: Tuple[str, ...]
    tokens: Tuple[TextLexicalToken, ...]
    token_count: int
    word_count: int
    number_count: int
    punctuation_count: int
    symbol_count: int
    separator_count: int
    line_count: int
    max_token_bytes: int
    status: str
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("rule_lexical_trace", self.version_tag, self)


@dataclass(frozen=True)
class TextSubwordPiece:
    ordinal: int
    lexical_ordinal: int
    kind: TextSubwordPieceKind
    byte_offset: int
    byte_length: int
    rule_id: str
    surface: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextSubwordTokenization:
    benchmark_id: str
    document_id: str
    workflow_lane: str
    benchmark_label: str
    promotion_target: str
    vocabulary_source: str
    rules_seen: Tuple[str, ...]
    pieces: Tuple[TextSubwordPiece, ...]
    vocabulary_size: int
    lexical_token_count: int
    eligible_token_count: int
    whole_token_count: int
    split_token_count: int
    fallback_token_count: int
    subword_count: int
    max_subword_bytes: int
    mean_subwords_per_token: float
    coverage_ratio: float
    version_tag: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("subword_tokenization", self.version_tag, self)


@dataclass(frozen=True)
class TextRetrievalDocument:
    document_id: str
    asset_path: str
    workflow_lane: str
    text: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextInvertedIndexTerm:
    ordinal: int
    term: str
    document_frequency: int
    collection_frequency: int
    inverse_document_frequency: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextInvertedIndexPosting:
    ordinal: int
    term_ordinal: int
    document_ordinal: int
    term: str
    document_id: str
    term_frequency: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextBM25Hit:
    ordinal: int
    document_ordinal: int
    document_id: str
    asset_path: str
    workflow_lane: str
    document_length: int
    matched_query_term_count: int
    score: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextBM25Alignment:
    alignment_id: str
    query_id: str
    workflow_lane: str
    benchmark_label: str
    promotion_target: str
    vocabulary_source: str
    indexed_document_ids: Tuple[str, ...]
    query_terms: Tuple[str, ...]
    rules_seen: Tuple[str, ...]
    terms: Tuple[TextInvertedIndexTerm, ...]
    postings: Tuple[TextInvertedIndexPosting, ...]
    hits: Tuple[TextBM25Hit, ...]
    document_count: int
    indexed_token_count: int
    vocabulary_size: int
    posting_count: int
    query_term_count: int
    matched_document_count: int
    average_document_length: float
    bm25_k1: float
    bm25_b: float
    best_score: float
    version_tag: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("bm25_alignment", self.version_tag, self)


@dataclass(frozen=True)
class TextRelationSeedEntity:
    ordinal: int
    lexical_start_ordinal: int
    lexical_end_ordinal: int
    byte_offset: int
    byte_length: int
    term_id: str
    term_domain: str
    rule_id: str
    surface: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextRelationSeed:
    ordinal: int
    head_entity_ordinal: int
    tail_entity_ordinal: int
    byte_offset: int
    byte_length: int
    relation_type: str
    rule_id: str
    evidence_text: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextRelationSeeding:
    seeding_id: str
    document_id: str
    workflow_lane: str
    benchmark_label: str
    promotion_target: str
    vocabulary_source: str
    matched_term_ids: Tuple[str, ...]
    rules_seen: Tuple[str, ...]
    entities: Tuple[TextRelationSeedEntity, ...]
    relations: Tuple[TextRelationSeed, ...]
    lexical_token_count: int
    candidate_token_count: int
    matched_entity_count: int
    seeded_relation_count: int
    connector_relation_count: int
    glossary_coverage_ratio: float
    version_tag: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("relation_seeding", self.version_tag, self)


class TextCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class TextGateDimension(str, Enum):
    PARSING_CORRECTNESS = "parsing_correctness"
    RETRIEVAL_AND_EXTRACTION = "retrieval_and_extraction"
    THROUGHPUT_AND_MEMORY = "throughput_and_memory"


@dataclass(frozen=True)
class TextAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    format_kind: TextFormatKind
    asset_path: str
    expected_encoding: TextEncodingKind
    expected_record_count: int
    workflow_lanes: Tuple[str, ...]
    thresholds: Mapping[str, float]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("text_acceptance_case", TEXT_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class TextFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: TextCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = 1
    version_tag: str = TEXT_FOUNDATION_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextObjectSemanticContract:
    object_id: str
    record_kind: str
    asset_path: str
    primary_key: str
    field_names: Tuple[str, ...]
    integration_fields: Tuple[str, ...]
    trace_fields: Tuple[str, ...]
    notes: str
    version_tag: str = TEXT_FOUNDATION_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: TextCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextAcceptanceGate:
    gate_id: str
    dimension: TextGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextAcceptanceGateReport:
    gate_id: str
    dimension: TextGateDimension
    metric_id: str
    comparator: str
    threshold: float
    measured_value: Optional[float]
    unit: str
    passed: bool
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: TextCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextRuntimeBinding:
    binding_id: str
    shared_layer: str
    target: str
    status: str
    diagnostic_label: str
    notes: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextWorkflowService:
    workflow_id: str
    status: str
    entrypoints: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextFoundationAlignmentEntry:
    alignment_id: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextAcceptanceThresholdEntry:
    profile_id: str
    metric_id: str
    value_type: str
    comparator: str
    threshold: float
    unit: str
    values: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextBridgePolicyEntry:
    policy_id: str
    statement: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextCapabilityCommitment:
    capability_id: str
    display_name: str
    commitment: TextCommitmentLevel
    stage: str
    workflow_lanes: Tuple[str, ...]
    formal_objects: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    promotion_target: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextPromotionMilestone:
    milestone_id: str
    capability_id: str
    current_stage: str
    target_stage: str
    owner_workflows: Tuple[str, ...]
    required_gate_ids: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    exit_criteria: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextExternalBridgePlan:
    bridge_id: str
    source_family: str
    target_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    commitment: TextCommitmentLevel
    scope: str
    replacement_plan: str
    exit_condition: str
    fallback_path: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextFormalAssetReturnPath:
    asset_id: str
    return_target: str
    source_workflows: Tuple[str, ...]
    required_stage: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextDependencyAlignment:
    relation_id: str
    target_id: str
    target_label: str
    target_type: str
    relation_kind: str
    status: str
    contract_summary: str
    evidence_assets: Tuple[str, ...]
    notes: str
    version_tag: str = TEXT_FOUNDATION_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextDocumentationAsset:
    document_id: str
    title: str
    asset_path: str
    coverage_tags: Tuple[str, ...]
    primary_audience: str
    status: str
    version_tag: str = TEXT_FOUNDATION_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextStageChecklistItem:
    checklist_id: str
    area: str
    objective: str
    deliverables: Tuple[str, ...]
    completion_signal: str
    status: str
    owner_workflows: Tuple[str, ...]
    evidence_assets: Tuple[str, ...]
    version_tag: str = TEXT_FOUNDATION_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextAcceptanceCaseReport:
    case_id: str
    asset_path: str
    expected_format: TextFormatKind
    observed_format: TextFormatKind
    expected_encoding: TextEncodingKind
    observed_encoding: TextEncodingKind
    expected_record_count: int
    observed_record_count: int
    character_count: int
    decoded_character_ratio: float
    control_code_residue: int
    normalized_bytes_per_character: float
    metadata_overhead_ratio: float
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TextAcceptanceEvaluation:
    metrics: Mapping[str, float]
    case_reports: Tuple[TextAcceptanceCaseReport, ...]
    gate_reports: Tuple[TextAcceptanceGateReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("text_acceptance_evaluation", TEXT_FOUNDATION_VERSION, self)


@dataclass(frozen=True)
class TextFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    workflows_served: Tuple[Mapping[str, Any], ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Any]
    acceptance_cases: Tuple[TextAcceptanceCase, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    surface_packet: PythonSurfaceBackendPacket
    packet_acceptance_case_ids: Tuple[str, ...] = ()
    supplemental_acceptance_case_ids: Tuple[str, ...] = ()
    supplemental_acceptance_cases: Tuple[TextAcceptanceCase, ...] = ()
    packet_acceptance_gate_ids: Tuple[str, ...] = ()
    supplemental_acceptance_gate_ids: Tuple[str, ...] = ()
    supplemental_acceptance_gates: Tuple[TextAcceptanceGate, ...] = ()
    packet_lexical_trace_ids: Tuple[str, ...] = ()
    supplemental_lexical_trace_ids: Tuple[str, ...] = ()
    supplemental_lexical_trace_samples: Tuple[TextLexicalTrace, ...] = ()
    workflow_services: Tuple[TextWorkflowService, ...] = ()
    shared_foundation_entries: Tuple[TextFoundationAlignmentEntry, ...] = ()
    acceptance_threshold_entries: Tuple[TextAcceptanceThresholdEntry, ...] = ()
    external_bridge_policy_entries: Tuple[TextBridgePolicyEntry, ...] = ()
    formal_objects: Tuple[TextFormalObject, ...] = ()
    object_semantic_contracts: Tuple[TextObjectSemanticContract, ...] = ()
    workflows: Tuple[TextWorkflowContract, ...] = ()
    acceptance_gates: Tuple[TextAcceptanceGate, ...] = ()
    template_assets: Tuple[TextTemplateAsset, ...] = ()
    runtime_bindings: Tuple[TextRuntimeBinding, ...] = ()
    capability_commitments: Tuple[TextCapabilityCommitment, ...] = ()
    promotion_milestones: Tuple[TextPromotionMilestone, ...] = ()
    external_bridge_plans: Tuple[TextExternalBridgePlan, ...] = ()
    formal_asset_return_paths: Tuple[TextFormalAssetReturnPath, ...] = ()
    dependency_alignments: Tuple[TextDependencyAlignment, ...] = ()
    documentation_assets: Tuple[TextDocumentationAsset, ...] = ()
    stage_checklist: Tuple[TextStageChecklistItem, ...] = ()
    lexical_trace_samples: Tuple[TextLexicalTrace, ...] = ()
    all_lexical_trace_samples: Tuple[TextLexicalTrace, ...] = ()
    reference_profiles: Tuple[str, ...] = ()
    missing_asset_paths: Tuple[str, ...] = ()
    fallback_mismatch_ids: Tuple[str, ...] = ()
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("foundation_packet", self.version_semantics, self)


@dataclass(frozen=True)
class TextFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet: TextFoundationPacket
    corpus_catalog: Tuple[TextCorpusCatalogEntry, ...]
    literature_tasks: Tuple[LiteratureParsingTask, ...]
    term_glossary: Tuple[TermAliasRecord, ...]
    relation_samples: Tuple[EntityRelationSample, ...]
    template_assets: Tuple[TextTemplateAsset, ...]
    runtime_bindings: Tuple[TextRuntimeBinding, ...]
    capability_commitments: Tuple[TextCapabilityCommitment, ...]
    promotion_milestones: Tuple[TextPromotionMilestone, ...]
    dependency_alignments: Tuple[TextDependencyAlignment, ...]
    documentation_assets: Tuple[TextDocumentationAsset, ...]
    stage_checklist: Tuple[TextStageChecklistItem, ...]
    formal_asset_return_paths: Tuple[TextFormalAssetReturnPath, ...]
    acceptance_evaluation: TextAcceptanceEvaluation
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    lexical_trace_samples: Tuple[TextLexicalTrace, ...] = ()
    supplemental_lexical_trace_samples: Tuple[TextLexicalTrace, ...] = ()
    packet_acceptance_case_reports: Tuple[TextAcceptanceCaseReport, ...] = ()
    supplemental_acceptance_case_reports: Tuple[TextAcceptanceCaseReport, ...] = ()
    acceptance_case_reports: Tuple[TextAcceptanceCaseReport, ...] = ()
    packet_acceptance_gate_reports: Tuple[TextAcceptanceGateReport, ...] = ()
    supplemental_acceptance_gate_reports: Tuple[TextAcceptanceGateReport, ...] = ()
    acceptance_gate_reports: Tuple[TextAcceptanceGateReport, ...] = ()
    failing_gate_ids: Tuple[str, ...] = ()
    schema_version: int = 1
    version_tag: str = TEXT_FOUNDATION_VERSION
    workspace_object_kind: str = TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND
    audit_passed: bool = False
    passed: bool = False

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("workspace_entry", TEXT_FOUNDATION_VERSION, self)

    def catalog_find(self, corpus_id: str) -> Optional[TextCorpusCatalogEntry]:
        return _find_workspace_entry_item(self.corpus_catalog, "corpus_id", corpus_id)

    def task_sheet_find(self, task_id: str) -> Optional[LiteratureParsingTask]:
        return _find_workspace_entry_item(self.literature_tasks, "task_id", task_id)

    def term_alias_find(self, term_id: str) -> Optional[TermAliasRecord]:
        return _find_workspace_entry_item(self.term_glossary, "term_id", term_id)

    def relation_sample_find(self, sample_id: str) -> Optional[EntityRelationSample]:
        return _find_workspace_entry_item(self.relation_samples, "sample_id", sample_id)

    def template_asset_find(self, template_id: str) -> Optional[TextTemplateAsset]:
        return _find_workspace_entry_item(self.template_assets, "template_id", template_id)

    def runtime_binding_find(self, binding_id: str) -> Optional[TextRuntimeBinding]:
        return _find_workspace_entry_item(self.runtime_bindings, "binding_id", binding_id)

    def capability_commitment_find(
        self,
        capability_id: str,
    ) -> Optional[TextCapabilityCommitment]:
        return _find_workspace_entry_item(
            self.capability_commitments,
            "capability_id",
            capability_id,
        )

    def promotion_milestone_find(
        self,
        milestone_id: str,
    ) -> Optional[TextPromotionMilestone]:
        return _find_workspace_entry_item(
            self.promotion_milestones,
            "milestone_id",
            milestone_id,
        )

    def dependency_alignment_find(
        self,
        relation_id: str,
    ) -> Optional[TextDependencyAlignment]:
        return _find_workspace_entry_item(
            self.dependency_alignments,
            "relation_id",
            relation_id,
        )

    def documentation_asset_find(self, document_id: str) -> Optional[TextDocumentationAsset]:
        return _find_workspace_entry_item(self.documentation_assets, "document_id", document_id)

    def external_bridge_plan_find(self, bridge_id: str) -> Optional[TextExternalBridgePlan]:
        return _find_workspace_entry_item(
            self.foundation_packet.external_bridge_plans,
            "bridge_id",
            bridge_id,
        )

    def formal_asset_return_path_find(self, asset_id: str) -> Optional[TextFormalAssetReturnPath]:
        return _find_workspace_entry_item(self.formal_asset_return_paths, "asset_id", asset_id)

    def stage_checklist_find(self, checklist_id: str) -> Optional[TextStageChecklistItem]:
        return _find_workspace_entry_item(self.stage_checklist, "checklist_id", checklist_id)

    def lexical_trace_sample_find(self, trace_id: str) -> Optional[TextLexicalTrace]:
        return _find_workspace_entry_item(
            self.lexical_trace_samples + self.supplemental_lexical_trace_samples,
            "trace_id",
            trace_id,
        )

    def acceptance_case_report_find(self, case_id: str) -> Optional[TextAcceptanceCaseReport]:
        return _find_workspace_entry_item(self.acceptance_case_reports, "case_id", case_id)

    def acceptance_gate_report_find(self, gate_id: str) -> Optional[TextAcceptanceGateReport]:
        return _find_workspace_entry_item(self.acceptance_gate_reports, "gate_id", gate_id)


def _find_workspace_entry_item(items: Sequence[Any], field_name: str, value: str) -> Optional[Any]:
    if not value:
        return None
    for item in items:
        if getattr(item, field_name, None) == value:
            return item
    return None


def _workspace_boundary_diagnostics(
    capability_commitments: Sequence[TextCapabilityCommitment],
    promotion_milestones: Sequence[TextPromotionMilestone],
    bridge_plans: Sequence[TextExternalBridgePlan],
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    commitment_by_id = {item.capability_id: item for item in capability_commitments}
    milestone_by_capability = {item.capability_id: item for item in promotion_milestones}
    required_boundaries = (
        (
            "encoding_detection_and_repair",
            TextCommitmentLevel.PUBLIC_MAINLINE,
            TEXT_FOUNDATION_STAGE,
            "frozen_public_mainline",
            TEXT_FOUNDATION_STAGE,
        ),
        (
            "rule_lexical_analysis",
            TextCommitmentLevel.INTERNAL_VALIDATION,
            TEXT_FOUNDATION_STAGE,
            "first_usable_capability",
            "first_usable_capability",
        ),
    )

    for (
        capability_id,
        expected_commitment,
        expected_stage,
        expected_promotion_target,
        expected_target_stage,
    ) in required_boundaries:
        commitment = commitment_by_id.get(capability_id)
        if commitment is None:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_REQUIRED_CAPABILITY_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="required foundation-stage capability commitment is missing",
                    context={"capability_id": capability_id},
                )
            )
            continue
        if (
            commitment.commitment != expected_commitment
            or commitment.stage != expected_stage
            or commitment.promotion_target != expected_promotion_target
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CAPABILITY_BOUNDARY_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="capability commitment drifted from the frozen foundation-stage public/internal boundary",
                    context={
                        "capability_id": capability_id,
                        "expected_commitment": expected_commitment.value,
                        "observed_commitment": commitment.commitment.value,
                        "expected_stage": expected_stage,
                        "observed_stage": commitment.stage,
                        "expected_promotion_target": expected_promotion_target,
                        "observed_promotion_target": commitment.promotion_target,
                    },
                )
            )

        milestone = milestone_by_capability.get(capability_id)
        if milestone is None:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_REQUIRED_PROMOTION_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="required foundation-stage promotion milestone is missing",
                    context={"capability_id": capability_id},
                )
            )
            continue
        if (
            milestone.current_stage != TEXT_FOUNDATION_STAGE
            or milestone.target_stage != expected_target_stage
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_PROMOTION_TARGET_STAGE_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="promotion milestone drifted from the frozen foundation-stage target boundary",
                    context={
                        "capability_id": capability_id,
                        "milestone_id": milestone.milestone_id,
                        "expected_current_stage": TEXT_FOUNDATION_STAGE,
                        "observed_current_stage": milestone.current_stage,
                        "expected_target_stage": expected_target_stage,
                        "observed_target_stage": milestone.target_stage,
                    },
                )
            )

    for bridge_plan in bridge_plans:
        if bridge_plan.commitment != TextCommitmentLevel.INTERNAL_VALIDATION:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_BRIDGE_COMMITMENT_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="temporary bridge escaped internal-validation-only commitment during foundation freeze",
                    context={
                        "bridge_id": bridge_plan.bridge_id,
                        "observed_commitment": bridge_plan.commitment.value,
                    },
                )
            )
        missing_fields = tuple(
            field_name
            for field_name, value in (
                ("scope", bridge_plan.scope),
                ("replacement_plan", bridge_plan.replacement_plan),
                ("fallback_path", bridge_plan.fallback_path),
                ("exit_condition", bridge_plan.exit_condition),
            )
            if not str(value).strip()
        )
        if missing_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_BRIDGE_EXIT_PLAN_INCOMPLETE",
                    severity=DiagnosticSeverity.WARNING,
                    message="temporary bridge is missing required scope, replacement, fallback, or exit-plan fields",
                    context={"bridge_id": bridge_plan.bridge_id, "missing_fields": missing_fields},
                )
            )
        if not bridge_plan.diagnostic_code.strip():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_BRIDGE_DIAGNOSTIC_CODE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="temporary bridge is missing the frozen diagnostic code required for runtime tracing",
                    context={"bridge_id": bridge_plan.bridge_id},
                )
            )

    return tuple(diagnostics)


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    with (_asset_dir() / "text_foundation_freeze.json").open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _load_jsonl(name: str) -> Tuple[Mapping[str, Any], ...]:
    rows = []
    with (_asset_dir() / name).open("r", encoding="utf-8") as handle:
        for line in handle:
            line = line.strip()
            if line:
                rows.append(json.loads(line))
    return tuple(rows)


def _field_names_for_type(cls: type[Any]) -> Tuple[str, ...]:
    return tuple(field.name for field in fields(cls))


def _jsonl_field_names(name: str) -> Tuple[str, ...]:
    ordered = []
    seen = set()
    for row in _load_jsonl(name):
        for key in row.keys():
            if key not in seen:
                seen.add(key)
                ordered.append(str(key))
    return tuple(ordered)


def _fnv1a64(data: bytes) -> int:
    hash_value = 1469598103934665603
    for byte in data:
        hash_value ^= byte
        hash_value *= 1099511628211
        hash_value &= 0xFFFFFFFFFFFFFFFF
    return hash_value


def _line_count(text: str) -> int:
    if not text:
        return 0
    return text.count("\n") + (0 if text.endswith("\n") else 1)


def _record_count(text: str, format_kind: TextFormatKind) -> int:
    lines = [line for line in text.splitlines() if line.strip()]
    if format_kind is TextFormatKind.CSV:
        return max(len(lines) - 1, 0)
    if format_kind is TextFormatKind.JSONL:
        return len(lines)
    return int(bool(text.strip()))


def _format_from_path(path: Path) -> TextFormatKind:
    lower = path.name.lower()
    if lower.endswith(".jsonl"):
        return TextFormatKind.JSONL
    if lower.endswith(".csv"):
        return TextFormatKind.CSV
    if lower.endswith(".jats.xml"):
        return TextFormatKind.JATS
    if lower.endswith(".tei.xml"):
        return TextFormatKind.TEI
    if lower.endswith(".xml"):
        return TextFormatKind.XML
    if lower.endswith(".txt"):
        return TextFormatKind.TXT
    return TextFormatKind.UNKNOWN


def _ordered_unique(values: Sequence[str]) -> Tuple[str, ...]:
    ordered = []
    seen = set()
    for value in values:
        normalized = str(value).strip()
        if normalized and normalized not in seen:
            seen.add(normalized)
            ordered.append(normalized)
    return tuple(ordered)


def _select_named_subset(
    items: Sequence[Any],
    item_ids: Sequence[str],
    get_id,
) -> Tuple[Tuple[Any, ...], Tuple[str, ...]]:
    mapping = {str(get_id(item)): item for item in items}
    selected = []
    missing = []
    seen = set()
    for item_id in item_ids:
        normalized = str(item_id).strip()
        if not normalized or normalized in seen:
            continue
        seen.add(normalized)
        item = mapping.get(normalized)
        if item is None:
            missing.append(normalized)
            continue
        selected.append(item)
    return tuple(selected), tuple(missing)


def _foundation_packet_acceptance_case_ids() -> Tuple[str, ...]:
    configured = _ordered_unique(
        str(name) for name in _foundation_asset().get("foundation_packet_acceptance_case_ids", ())
    )
    return configured or _TEXT_FOUNDATION_PACKET_ACCEPTANCE_CASE_IDS


def _foundation_packet_acceptance_gate_ids() -> Tuple[str, ...]:
    configured = _ordered_unique(
        str(name) for name in _foundation_asset().get("foundation_packet_acceptance_gate_ids", ())
    )
    return configured or _TEXT_FOUNDATION_PACKET_ACCEPTANCE_GATE_IDS


def _supplemental_acceptance_gate_ids() -> Tuple[str, ...]:
    configured = _ordered_unique(
        str(name) for name in _foundation_asset().get("supplemental_acceptance_gate_ids", ())
    )
    if configured:
        return configured
    packet_gate_ids = set(_foundation_packet_acceptance_gate_ids())
    return tuple(
        gate.gate_id
        for gate in text_acceptance_gates(public_only=False)
        if gate.gate_id not in packet_gate_ids
    )


def _foundation_packet_lexical_trace_ids() -> Tuple[str, ...]:
    return _ordered_unique(
        str(name) for name in _foundation_asset().get("foundation_packet_lexical_trace_ids", ())
    )


def _alias_descriptors(aliases: Sequence[Mapping[str, Any]]) -> Tuple[Mapping[str, Any], ...]:
    rows = []
    for alias in aliases:
        rows.append(
            {
                "alias": str(alias.get("alias", "")).strip(),
                "language": str(alias.get("language", "")).strip(),
                "source": str(alias.get("source", "")).strip(),
                "confidence": float(alias.get("confidence", 0.0)),
            }
        )
    return tuple(rows)


def _entity_ids(entities: Sequence[Mapping[str, Any]]) -> Tuple[str, ...]:
    return _ordered_unique(str(entity.get("entity_id", "")).strip() for entity in entities)


def _relation_ids(relations: Sequence[Mapping[str, Any]]) -> Tuple[str, ...]:
    return _ordered_unique(str(relation.get("relation_id", "")).strip() for relation in relations)


def _normalize_metadata_field_name(value: str) -> str:
    lowered = re.sub(r"[^0-9a-zA-Z]+", "_", value.strip().lower()).strip("_")
    return lowered


def _refine_format_from_text(format_kind: TextFormatKind, text: str) -> TextFormatKind:
    if format_kind is not TextFormatKind.XML:
        return format_kind
    stripped = text.lstrip()
    if "<TEI" in stripped or "<teiHeader" in stripped:
        return TextFormatKind.TEI
    if "<article" in stripped and ("<journal-meta" in stripped or "<article-meta" in stripped):
        return TextFormatKind.JATS
    return format_kind


def _extract_text_header_metadata(text: str) -> Tuple[Tuple[str, ...], Dict[str, Any]]:
    fields = []
    declarations: Dict[str, Any] = {}
    for line in text.splitlines():
        if not line.strip():
            break
        if ":" not in line:
            break
        key, value = line.split(":", 1)
        field_name = _normalize_metadata_field_name(key)
        normalized_value = value.strip()
        if field_name and normalized_value:
            fields.append(field_name)
            declarations[field_name] = normalized_value
    return _ordered_unique(fields), declarations


def _extract_csv_metadata(text: str) -> Tuple[Tuple[str, ...], Dict[str, Any]]:
    reader = csv.reader(text.splitlines())
    header = next(reader, [])
    columns = _ordered_unique(_normalize_metadata_field_name(column) for column in header)
    declarations: Dict[str, Any] = {}
    if columns:
        declarations["columns"] = columns
        declarations["header_width"] = len(columns)
    return columns, declarations


def _extract_jsonl_metadata(text: str) -> Tuple[Tuple[str, ...], Dict[str, Any]]:
    keys = []
    for line in text.splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        try:
            payload = json.loads(stripped)
        except json.JSONDecodeError:
            continue
        if isinstance(payload, dict):
            keys.extend(_normalize_metadata_field_name(key) for key in payload.keys())
    keys = _ordered_unique(key for key in keys if key)
    declarations: Dict[str, Any] = {}
    if keys:
        declarations["stream_keys"] = keys
        declarations["stream_key_count"] = len(keys)
    return keys, declarations


def _xml_local_name(tag: str) -> str:
    if "}" in tag:
        return tag.rsplit("}", 1)[-1]
    return tag


def _extract_xml_metadata(raw: bytes, text: str, format_kind: TextFormatKind) -> Tuple[Tuple[str, ...], Dict[str, Any]]:
    fields = []
    declarations: Dict[str, Any] = {}
    declaration_match = re.match(
        r"\s*<\?xml\s+version\s*=\s*(['\"])([^'\"]+)\1(?:\s+encoding\s*=\s*(['\"])([^'\"]+)\3)?",
        text,
    )
    if declaration_match:
        declarations["xml_version"] = declaration_match.group(2)
        fields.append("xml_version")
        if declaration_match.group(4):
            declarations["declared_encoding"] = declaration_match.group(4)
            fields.append("declared_encoding")
    try:
        root = ElementTree.fromstring(text)
    except ElementTree.ParseError:
        return _ordered_unique(fields), declarations

    root_name = _xml_local_name(root.tag)
    declarations["root_tag"] = root_name
    fields.append("root_tag")
    if format_kind is TextFormatKind.JATS:
        article_type = root.attrib.get("article-type", "").strip()
        dtd_version = root.attrib.get("dtd-version", "").strip()
        if article_type:
            declarations["article_type"] = article_type
            fields.append("article_type")
        if dtd_version:
            declarations["dtd_version"] = dtd_version
            fields.append("dtd_version")
    elif format_kind is TextFormatKind.TEI:
        tei_version = root.attrib.get("version", "").strip()
        tei_xml_id = (
            root.attrib.get("{http://www.w3.org/XML/1998/namespace}id")
            or root.attrib.get("xml:id", "")
        ).strip()
        if tei_version:
            declarations["tei_version"] = tei_version
            fields.append("tei_version")
        if tei_xml_id:
            declarations["tei_xml_id"] = tei_xml_id
            fields.append("tei_xml_id")
    language_hint = (root.attrib.get("{http://www.w3.org/XML/1998/namespace}lang") or "").strip()
    if language_hint:
        declarations["language_hint"] = language_hint
        fields.append("language_hint")

    tei_units = []
    tei_precision = ""
    for element in root.iter():
        local_name = _xml_local_name(element.tag)
        local_name_fold = local_name.lower()
        text_value = (element.text or "").strip()
        if local_name_fold == "journal-title" and text_value and "journal_title" not in declarations:
            declarations["journal_title"] = text_value
            fields.append("journal_title")
        elif local_name_fold == "article-title" and text_value and "article_title" not in declarations:
            declarations["article_title"] = text_value
            fields.append("article_title")
        elif local_name_fold == "article-id" and text_value and "article_id" not in declarations:
            declarations["article_id"] = text_value
            fields.append("article_id")
        elif local_name_fold == "custom-meta":
            meta_name = ""
            meta_value = ""
            for child in element:
                child_name = _xml_local_name(child.tag)
                child_name_fold = child_name.lower()
                child_text = (child.text or "").strip()
                if child_name_fold == "meta-name":
                    meta_name = _normalize_metadata_field_name(child_text)
                elif child_name_fold == "meta-value":
                    meta_value = child_text
            if meta_name and meta_value:
                declarations[meta_name] = meta_value
                fields.append(meta_name)
        elif format_kind is TextFormatKind.TEI and local_name_fold == "title" and text_value and "tei_title" not in declarations:
            declarations["tei_title"] = text_value
            fields.append("tei_title")
        elif format_kind is TextFormatKind.TEI and local_name_fold == "author" and text_value and "tei_author" not in declarations:
            declarations["tei_author"] = text_value
            fields.append("tei_author")
        elif format_kind is TextFormatKind.TEI and local_name_fold == "idno" and text_value and "tei_document_id" not in declarations:
            declarations["tei_document_id"] = text_value
            fields.append("tei_document_id")
        elif format_kind is TextFormatKind.TEI and local_name_fold == "note":
            note_type = str(element.attrib.get("type", "")).strip().lower()
            if note_type == "unit-declaration" and text_value:
                tei_units.append(text_value)
            elif note_type == "precision-declaration" and text_value and not tei_precision:
                tei_precision = text_value
    if format_kind is TextFormatKind.TEI and tei_units:
        declarations["unit_declaration"] = "; ".join(tei_units)
        fields.append("unit_declaration")
    if format_kind is TextFormatKind.TEI and tei_precision:
        declarations["precision_declaration"] = tei_precision
        fields.append("precision_declaration")
    if "declared_encoding" not in declarations:
        encoding_match = re.search(br"encoding\s*=\s*(['\"])([^'\"]+)\1", raw)
        if encoding_match:
            declarations["declared_encoding"] = encoding_match.group(2).decode("ascii", errors="ignore")
            fields.append("declared_encoding")
    return _ordered_unique(fields), declarations


def _metadata_field_priority(format_kind: TextFormatKind) -> Tuple[str, ...]:
    if format_kind is TextFormatKind.JATS:
        return (
            "xml_version",
            "declared_encoding",
            "root_tag",
            "article_type",
            "dtd_version",
            "language_hint",
            "article_id",
            "journal_title",
            "article_title",
            "unit_declaration",
            "precision_declaration",
        )
    if format_kind is TextFormatKind.TEI:
        return (
            "xml_version",
            "declared_encoding",
            "root_tag",
            "tei_version",
            "tei_xml_id",
            "language_hint",
            "tei_title",
            "tei_author",
            "tei_document_id",
            "unit_declaration",
            "precision_declaration",
        )
    if format_kind is TextFormatKind.XML:
        return (
            "xml_version",
            "declared_encoding",
            "root_tag",
            "language_hint",
        )
    return ()


def _stabilize_metadata_contract_order(
    format_kind: TextFormatKind,
    fields: Sequence[str],
    declarations: Mapping[str, Any],
) -> Tuple[Tuple[str, ...], Dict[str, Any]]:
    preferred_order = _metadata_field_priority(format_kind)
    ordered_fields = []
    ordered_declarations: Dict[str, Any] = {}

    if preferred_order:
        for field_name in preferred_order:
            if field_name in fields:
                ordered_fields.append(field_name)
        for field_name in fields:
            if field_name not in ordered_fields:
                ordered_fields.append(field_name)
    else:
        ordered_fields.extend(fields)

    for field_name in ordered_fields:
        if field_name in declarations:
            ordered_declarations[field_name] = declarations[field_name]
    for key, value in declarations.items():
        if key not in ordered_declarations:
            ordered_declarations[key] = value

    return tuple(ordered_fields), ordered_declarations


def _extract_metadata_declarations(
    raw: bytes,
    text: str,
    format_kind: TextFormatKind,
) -> Tuple[Tuple[str, ...], Dict[str, Any], Tuple[DiagnosticRecord, ...]]:
    diagnostics = []
    if format_kind is TextFormatKind.TXT:
        fields, declarations = _extract_text_header_metadata(text)
    elif format_kind is TextFormatKind.CSV:
        fields, declarations = _extract_csv_metadata(text)
    elif format_kind is TextFormatKind.JSONL:
        fields, declarations = _extract_jsonl_metadata(text)
    elif format_kind in (TextFormatKind.XML, TextFormatKind.JATS, TextFormatKind.TEI):
        fields, declarations = _extract_xml_metadata(raw, text, format_kind)
    else:
        fields, declarations = (), {}

    fields, declarations = _stabilize_metadata_contract_order(format_kind, fields, declarations)

    if fields:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_METADATA_CAPTURED",
                severity=DiagnosticSeverity.INFO,
                message="Structured metadata declarations were captured into the formal intake object",
                context={"format": format_kind.value, "field_count": len(fields)},
            )
        )
    if format_kind in (TextFormatKind.XML, TextFormatKind.JATS, TextFormatKind.TEI) and not declarations.get("declared_encoding"):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_DECLARED_ENCODING_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="Structured XML intake should carry an explicit declared encoding",
                context={"format": format_kind.value},
            )
        )
    return fields, declarations, tuple(diagnostics)


def _encoding_matches(expected: TextEncodingKind, observed: TextEncodingKind) -> bool:
    if expected is observed:
        return True
    if expected is TextEncodingKind.UTF8 and observed is TextEncodingKind.ASCII:
        return True
    return False


def _declared_encoding_matches(observed: TextEncodingKind, declared: str) -> bool:
    normalized = _normalize_encoding_label(declared)
    if not normalized:
        return True
    if normalized == "utf-16":
        return observed in (TextEncodingKind.UTF16_LE, TextEncodingKind.UTF16_BE)
    if normalized in (TextEncodingKind.UTF8.value, TextEncodingKind.UTF8_BOM.value):
        return observed in (TextEncodingKind.UTF8, TextEncodingKind.UTF8_BOM, TextEncodingKind.ASCII)

    declared_kind = _encoding_kind(normalized)
    if declared_kind is TextEncodingKind.UNKNOWN:
        return False
    return _encoding_matches(declared_kind, observed)


def _format_matches(expected: TextFormatKind, observed: TextFormatKind) -> bool:
    if expected is observed:
        return True
    if expected is TextFormatKind.XML and observed in (TextFormatKind.JATS, TextFormatKind.TEI):
        return True
    return False


def _bridge_matches_catalog_entry(
    bridge_plan: "TextExternalBridgePlan",
    catalog_entry: TextCorpusCatalogEntry,
) -> bool:
    if bridge_plan.source_family == "xml":
        return catalog_entry.format_kind in (
            TextFormatKind.XML,
            TextFormatKind.JATS,
            TextFormatKind.TEI,
        )
    suffixes = tuple(suffix.lower() for suffix in Path(catalog_entry.asset_path).suffixes)
    if bridge_plan.source_family == "pdf":
        return ".pdf" in suffixes
    if bridge_plan.source_family == "epub":
        return ".epub" in suffixes
    if bridge_plan.source_family == "office":
        return any(
            suffix in suffixes
            for suffix in (".doc", ".docx", ".ppt", ".pptx", ".xls", ".xlsx")
        )
    return False


def _metric_passes(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == ">=":
        return bool(actual >= threshold)
    if comparator == "<=":
        return bool(actual <= threshold)
    if comparator == "==":
        return bool(actual == threshold)
    raise ValueError(f"Unsupported comparator: {comparator}")


def _required_value_present(value: Any) -> bool:
    if value is None:
        return False
    if isinstance(value, str):
        return bool(value.strip())
    if isinstance(value, Mapping):
        return bool(value)
    if isinstance(value, Sequence) and not isinstance(value, (str, bytes, bytearray)):
        return bool(value)
    return True


def _control_code_residue(text: str) -> int:
    return sum(1 for ch in text if (ord(ch) < 32 and ch not in ("\n", "\t")) or ord(ch) == 127)


def _report_metadata_overhead_ratio(report: TextIntakeReport) -> float:
    values = (
        report.version_tag,
        report.document_id,
        report.asset_path,
        report.format_kind.value,
        report.source_encoding.value,
        report.normalized_encoding.value,
        report.declared_encoding,
        report.byte_count,
        report.character_count,
        report.line_count,
        report.record_count,
        report.content_hash_fnv1a,
        report.repair_count,
        report.structure_profile,
        report.metadata_fields,
        report.metadata_declarations,
        report.normalization_actions,
        report.workspace_object_kind,
        report.workflow_lane,
        report.project_space_family,
        report.integration_targets,
    )
    used_slots = sum(1 for value in values if _required_value_present(value))
    return float(used_slots / max(report.character_count, 1))


def _report_decoded_character_ratio(report: TextIntakeReport) -> float:
    repair_codes = {"HALA_TEXT_REPLACEMENT_CHAR"}
    repairs = sum(1 for item in report.diagnostics if item.code in repair_codes)
    if repairs == 0:
        return 1.0
    return max(0.0, 1.0 - float(repairs / max(report.character_count, 1)))


def _term_alias_field_completion(records: Sequence[TermAliasRecord]) -> float:
    satisfied = 0
    total = 0
    for record in records:
        alias_rows = tuple(record.aliases)
        checks = (
            record.term_id,
            record.canonical_name,
            record.primary_alias,
            record.domain,
            record.definition,
            alias_rows,
            record.alias_descriptors,
            record.workspace_object_kind,
            record.provenance,
            record.asset_path,
            record.revision,
            record.owner_workflows,
            record.lineage_tags,
            record.diagnostic_labels,
            record.metadata,
            record.status,
            record.alias_count,
            record.version_tag,
            record.version_trace,
            record.version_trace_count,
            record.diagnostic_trace_count,
            record.diagnostics,
        )
        for value in checks:
            total += 1
            if _required_value_present(value):
                satisfied += 1
        for alias in alias_rows:
            alias_checks = (
                alias.get("alias"),
                alias.get("language"),
                alias.get("source"),
                alias.get("confidence"),
            )
            for value in alias_checks:
                total += 1
                if _required_value_present(value):
                    satisfied += 1
    if total == 0:
        return 0.0
    return float(satisfied / total)


def _relation_sample_field_completion(samples: Sequence[EntityRelationSample]) -> float:
    satisfied = 0
    total = 0
    for sample in samples:
        checks = (
            sample.sample_id,
            sample.scenario,
            sample.source_corpus_id,
            sample.text,
            sample.head_term_id,
            sample.tail_term_id,
            sample.relation_type,
            sample.evidence_text,
            sample.asset_path,
            sample.workspace_object_kind,
            sample.consumer_workflows,
            sample.entities,
            sample.relations,
            sample.entity_ids,
            sample.relation_ids,
            sample.entity_count,
            sample.relation_count,
            sample.version_tag,
            sample.version_trace,
            sample.version_trace_count,
            sample.diagnostic_trace_count,
            sample.diagnostics,
        )
        for value in checks:
            total += 1
            if _required_value_present(value):
                satisfied += 1
        for entity in sample.entities:
            entity_checks = (
                entity.get("entity_id"),
                entity.get("surface"),
                entity.get("type"),
                entity.get("canonical_term_id"),
            )
            for value in entity_checks:
                total += 1
                if _required_value_present(value):
                    satisfied += 1
        for relation in sample.relations:
            relation_checks = (
                relation.get("relation_id"),
                relation.get("type"),
                relation.get("head"),
                relation.get("tail"),
                relation.get("evidence"),
            )
            for value in relation_checks:
                total += 1
                if _required_value_present(value):
                    satisfied += 1
    if total == 0:
        return 0.0
    return float(satisfied / total)


def _task_sheet_field_completion(tasks: Sequence[LiteratureParsingTask]) -> float:
    satisfied = 0
    total = 0
    for task in tasks:
        checks = (
            task.task_id,
            task.title,
            task.scenario,
            task.primary_role,
            task.input_object,
            task.output_object,
            task.workflow_id,
            task.acceptance_case_id,
            task.asset_path,
            task.commitment,
            task.input_corpus_ids,
            task.required_outputs,
            task.workflow_lanes,
            task.scheduler_lane,
            task.downstream_workflows,
            task.template_ids,
            task.acceptance_case_ids,
            task.status,
            task.version_tag,
            task.version_trace,
            task.version_trace_count,
            task.diagnostic_trace_count,
            task.diagnostics,
        )
        for value in checks:
            total += 1
            if _required_value_present(value):
                satisfied += 1
    if total == 0:
        return 0.0
    return float(satisfied / total)


def _lexical_trace_field_completion(traces: Sequence[TextLexicalTrace]) -> float:
    satisfied = 0
    total = 0
    for trace in traces:
        checks = (
            trace.trace_id,
            trace.document_id,
            trace.asset_path,
            trace.scenario,
            trace.workflow_lane,
            trace.benchmark_label,
            trace.promotion_target,
            trace.rules_seen,
            trace.tokens,
            trace.token_count,
            trace.word_count,
            trace.number_count,
            trace.punctuation_count,
            trace.symbol_count,
            trace.separator_count,
            trace.line_count,
            trace.max_token_bytes,
            trace.status,
            trace.version_tag,
            trace.version_trace,
            trace.diagnostics,
        )
        for value in checks:
            total += 1
            if _required_value_present(value):
                satisfied += 1
        for token in trace.tokens:
            token_checks = (
                token.ordinal,
                token.kind,
                token.byte_offset,
                token.byte_length,
                token.line,
                token.column,
                token.rule_id,
            )
            for value in token_checks:
                total += 1
                if _required_value_present(value):
                    satisfied += 1
            total += 1
            if token.surface != "":
                satisfied += 1
    if total == 0:
        return 0.0
    return float(satisfied / total)


def _public_encoding_variant_count(
    cases: Sequence[TextAcceptanceCase],
    reports: Sequence[TextAcceptanceCaseReport],
) -> float:
    report_by_id = {report.case_id: report for report in reports}
    observed_encodings = {
        report.observed_encoding.value
        for case in cases
        if case.public
        for report in (report_by_id.get(case.case_id),)
        if report is not None and _encoding_matches(report.expected_encoding, report.observed_encoding)
    }
    return float(len(observed_encodings))


def detect_text_encoding(raw: bytes) -> TextEncodingProbe:
    diagnostics = []
    byte_count = max(len(raw), 1)
    null_count = raw.count(0)
    lead_count = sum(1 for byte in raw if byte >= 0x80)

    if raw.startswith(b"\xef\xbb\xbf"):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_UTF8_BOM",
                severity=DiagnosticSeverity.INFO,
                message="UTF-8 BOM detected and scheduled for stripping",
                context={"encoding": "utf-8-sig"},
            )
        )
        return TextEncodingProbe(
            encoding=TextEncodingKind.UTF8_BOM,
            confidence=1.0,
            has_bom=True,
            valid_utf8=True,
            null_byte_ratio=null_count / byte_count,
            lead_byte_ratio=lead_count / byte_count,
            diagnostics=tuple(diagnostics),
        )

    if raw.startswith(b"\xff\xfe"):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_UTF16_LE_BOM",
                severity=DiagnosticSeverity.INFO,
                message="UTF-16LE BOM detected",
                context={"encoding": "utf-16-le"},
            )
        )
        return TextEncodingProbe(
            encoding=TextEncodingKind.UTF16_LE,
            confidence=1.0,
            has_bom=True,
            valid_utf8=False,
            null_byte_ratio=null_count / byte_count,
            lead_byte_ratio=lead_count / byte_count,
            diagnostics=tuple(diagnostics),
        )

    if raw.startswith(b"\xfe\xff"):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_UTF16_BE_BOM",
                severity=DiagnosticSeverity.INFO,
                message="UTF-16BE BOM detected",
                context={"encoding": "utf-16-be"},
            )
        )
        return TextEncodingProbe(
            encoding=TextEncodingKind.UTF16_BE,
            confidence=1.0,
            has_bom=True,
            valid_utf8=False,
            null_byte_ratio=null_count / byte_count,
            lead_byte_ratio=lead_count / byte_count,
            diagnostics=tuple(diagnostics),
        )

    if null_count * 4 >= len(raw) and len(raw) > 1:
        even_nulls = sum(1 for idx in range(0, len(raw), 2) if raw[idx] == 0)
        odd_nulls = sum(1 for idx in range(1, len(raw), 2) if raw[idx] == 0)
        if odd_nulls >= even_nulls * 2:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_UTF16_HEURISTIC",
                    severity=DiagnosticSeverity.INFO,
                    message="UTF-16LE inferred from alternating NUL bytes",
                    context={"encoding": "utf-16-le"},
                )
            )
            return TextEncodingProbe(
                encoding=TextEncodingKind.UTF16_LE,
                confidence=0.86,
                has_bom=False,
                valid_utf8=False,
                null_byte_ratio=null_count / byte_count,
                lead_byte_ratio=lead_count / byte_count,
                diagnostics=tuple(diagnostics),
            )
        if even_nulls >= odd_nulls * 2:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_UTF16_HEURISTIC",
                    severity=DiagnosticSeverity.INFO,
                    message="UTF-16BE inferred from alternating NUL bytes",
                    context={"encoding": "utf-16-be"},
                )
            )
            return TextEncodingProbe(
                encoding=TextEncodingKind.UTF16_BE,
                confidence=0.86,
                has_bom=False,
                valid_utf8=False,
                null_byte_ratio=null_count / byte_count,
                lead_byte_ratio=lead_count / byte_count,
                diagnostics=tuple(diagnostics),
            )

    if all(byte < 0x80 for byte in raw):
        return TextEncodingProbe(
            encoding=TextEncodingKind.ASCII,
            confidence=0.99,
            has_bom=False,
            valid_utf8=True,
            null_byte_ratio=null_count / byte_count,
            lead_byte_ratio=lead_count / byte_count,
            diagnostics=tuple(diagnostics),
        )

    try:
        raw.decode("utf-8")
        return TextEncodingProbe(
            encoding=TextEncodingKind.UTF8,
            confidence=0.98,
            has_bom=False,
            valid_utf8=True,
            null_byte_ratio=null_count / byte_count,
            lead_byte_ratio=lead_count / byte_count,
            diagnostics=tuple(diagnostics),
        )
    except UnicodeDecodeError:
        pass

    if any(byte in _CP1252_SPECIALS for byte in raw):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_CP1252_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="Byte stream is not valid UTF-8; CP1252 fallback was selected",
                context={"encoding": "cp1252"},
            )
        )
        chosen = TextEncodingKind.CP1252
        confidence = 0.68
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_LATIN1_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="Byte stream is not valid UTF-8; Latin-1 fallback was selected",
                context={"encoding": "latin-1"},
            )
        )
        chosen = TextEncodingKind.LATIN1
        confidence = 0.55

    return TextEncodingProbe(
        encoding=chosen,
        confidence=confidence,
        has_bom=False,
        valid_utf8=False,
        null_byte_ratio=null_count / byte_count,
        lead_byte_ratio=lead_count / byte_count,
        diagnostics=tuple(diagnostics),
    )


def _decode_raw_text(raw: bytes, probe: TextEncodingProbe) -> Tuple[str, Tuple[DiagnosticRecord, ...], int]:
    diagnostics = []
    if probe.encoding is TextEncodingKind.UTF8_BOM:
        text = raw.decode("utf-8-sig", errors="replace")
    elif probe.encoding is TextEncodingKind.UTF8:
        text = raw.decode("utf-8", errors="replace")
    elif probe.encoding is TextEncodingKind.ASCII:
        text = raw.decode("ascii", errors="strict")
    elif probe.encoding is TextEncodingKind.UTF16_LE:
        text = raw.decode("utf-16-le", errors="replace")
    elif probe.encoding is TextEncodingKind.UTF16_BE:
        text = raw.decode("utf-16-be", errors="replace")
    elif probe.encoding is TextEncodingKind.CP1252:
        text = raw.decode("cp1252", errors="replace")
    else:
        text = raw.decode("latin-1", errors="replace")

    replacement_count = text.count("\ufffd")
    if replacement_count:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_REPLACEMENT_CHAR",
                severity=DiagnosticSeverity.WARNING,
                message="Replacement characters were introduced during decode",
                context={"encoding": probe.encoding.value},
            )
        )
    return text, tuple(diagnostics), replacement_count


def _normalize_text(text: str) -> Tuple[str, Tuple[DiagnosticRecord, ...], int, Tuple[str, ...]]:
    diagnostics = []
    normalized = text
    actions = ["normalize:utf8"]
    if normalized.startswith("\ufeff"):
        normalized = normalized[1:]
        actions.append("strip:bom")
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_BOM_STRIPPED",
                severity=DiagnosticSeverity.INFO,
                message="Leading BOM was stripped from decoded text",
                context={"action": "strip_bom"},
            )
        )
    if "\r" in normalized:
        normalized = normalized.replace("\r\n", "\n").replace("\r", "\n")
        actions.append("normalize:newlines")
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_NEWLINES_NORMALIZED",
                severity=DiagnosticSeverity.INFO,
                message="Line endings were normalized to LF",
                context={"newline": "lf"},
            )
        )

    cleaned = []
    dropped_controls = 0
    for ch in normalized:
        code = ord(ch)
        if ch in ("\n", "\t"):
            cleaned.append(ch)
        elif code < 32 or code == 127:
            dropped_controls += 1
        else:
            cleaned.append(ch)

    normalized = "".join(cleaned)
    if dropped_controls:
        actions.append("drop:controls")
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_CONTROLS_DROPPED",
                severity=DiagnosticSeverity.WARNING,
                message="Control characters were dropped during normalization",
                context={"count": dropped_controls},
            )
        )
    return normalized, tuple(diagnostics), dropped_controls, _ordered_unique(actions)


def read_text_intake_report(path: str | Path, *, document_id: Optional[str] = None) -> TextIntakeReport:
    file_path = Path(path)
    raw = file_path.read_bytes()
    probe = detect_text_encoding(raw)
    decoded_text, decode_diags, replacement_count = _decode_raw_text(raw, probe)
    normalized_text, normalize_diags, dropped_controls, normalize_actions = _normalize_text(decoded_text)
    format_kind = _refine_format_from_text(_format_from_path(file_path), normalized_text)
    metadata_fields, metadata_declarations, metadata_diags = _extract_metadata_declarations(
        raw,
        normalized_text,
        format_kind,
    )
    asset_path = file_path.resolve().relative_to(_project_root()).as_posix()
    workspace_kind = (
        "structured_text_intake_report"
        if format_kind in (TextFormatKind.XML, TextFormatKind.JATS, TextFormatKind.TEI)
        else "text_intake_report"
    )
    normalization_actions = _ordered_unique(
        (
            f"detect:{probe.encoding.value}",
            *normalize_actions,
            {
                TextFormatKind.TXT: "extract:txt_headers",
                TextFormatKind.CSV: "extract:csv_header",
                TextFormatKind.JSONL: "extract:jsonl_keys",
                TextFormatKind.XML: "extract:xml_declarations",
                TextFormatKind.JATS: "extract:xml_declarations",
                TextFormatKind.TEI: "extract:xml_declarations",
            }.get(format_kind, ""),
        )
    )
    diagnostics = list(tuple(probe.diagnostics) + decode_diags + normalize_diags + metadata_diags)
    declared_encoding = str(metadata_declarations.get("declared_encoding", ""))
    if (
        format_kind in (TextFormatKind.XML, TextFormatKind.JATS, TextFormatKind.TEI)
        and declared_encoding
        and not _declared_encoding_matches(probe.encoding, declared_encoding)
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_DECLARED_ENCODING_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="Structured XML declared encoding does not match the observed source encoding",
                context={
                    "format": format_kind.value,
                    "declared_encoding": declared_encoding,
                    "normalized_declared_encoding": _normalize_encoding_label(declared_encoding),
                    "observed_encoding": probe.encoding.value,
                },
            )
        )
    structure_profile = {
        TextFormatKind.TXT: "plain_text_header_block",
        TextFormatKind.CSV: "tabular_csv_header",
        TextFormatKind.JSONL: "jsonl_object_stream",
        TextFormatKind.XML: "xml_document",
        TextFormatKind.JATS: "jats_article",
        TextFormatKind.TEI: "tei_document",
    }.get(format_kind, "unstructured_text")
    return TextIntakeReport(
        version_tag="text-intake-report.v1",
        document_id=document_id or file_path.stem,
        asset_path=asset_path,
        format_kind=format_kind,
        source_encoding=probe.encoding,
        normalized_encoding=TextEncodingKind.UTF8,
        declared_encoding=declared_encoding,
        byte_count=len(raw),
        character_count=len(normalized_text),
        line_count=_line_count(normalized_text),
        record_count=_record_count(normalized_text, format_kind),
        content_hash_fnv1a=_fnv1a64(normalized_text.encode("utf-8")),
        repair_count=replacement_count + dropped_controls,
        structure_profile=structure_profile,
        metadata_fields=metadata_fields,
        metadata_declarations=metadata_declarations,
        normalization_actions=normalization_actions,
        workspace_object_kind=workspace_kind,
        workflow_lane="text_intake_and_encoding_governance",
        project_space_family="hala_text",
        integration_targets=tuple(_foundation_asset().get("integration_targets", ())),
        normalized_text=normalized_text,
        diagnostics=tuple(diagnostics),
    )


def _lexical_word_start(ch: str) -> bool:
    return ch.isalpha() or ch in {"_", "'"} or ord(ch) >= 128


def _lexical_word_continue(ch: str) -> bool:
    return ch.isalnum() or ch in {"_", "'", "-", "/"} or ord(ch) >= 128


def _lexical_token(
    ordinal: int,
    kind: TextLexicalTokenKind,
    start_byte: int,
    surface: str,
    line: int,
    column: int,
    rule_id: str,
) -> TextLexicalToken:
    return TextLexicalToken(
        ordinal=ordinal,
        kind=kind,
        byte_offset=start_byte,
        byte_length=len(surface.encode("utf-8")),
        line=line,
        column=column,
        rule_id=rule_id,
        surface=surface,
    )


def build_text_lexical_trace(
    text: str,
    *,
    document_id: str = "text_document",
    asset_path: str = "",
    scenario: str = "",
    workflow_lane: str = "terminology_and_structure_parsing",
    benchmark_label: str = "stable_rule_chain_and_trace",
    promotion_target: str = "first_usable_capability",
    status: str = "internal_validation",
    version_tag: str = TEXT_FOUNDATION_VERSION,
    version_trace: Sequence[Mapping[str, Any]] = (),
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> TextLexicalTrace:
    tokens = []
    rules_seen = []
    seen_rules = set()
    index = 0
    byte_offset = 0
    line = 1
    column = 1
    word_count = 0
    number_count = 0
    punctuation_count = 0
    symbol_count = 0
    separator_count = 0
    max_token_bytes = 0

    def record_rule(rule_id: str) -> None:
        if rule_id not in seen_rules:
            seen_rules.add(rule_id)
            rules_seen.append(rule_id)

    while index < len(text):
        start_index = index
        start_byte = byte_offset
        start_line = line
        start_column = column
        ch = text[index]

        if ch == "\n":
            kind = TextLexicalTokenKind.SEPARATOR
            rule_id = "separator.newline"
            surface = "\n"
            index += 1
            byte_offset += 1
            line += 1
            column = 1
            separator_count += 1
        elif ch.isspace():
            kind = TextLexicalTokenKind.SEPARATOR
            rule_id = "separator.space"
            while index < len(text) and text[index].isspace() and text[index] != "\n":
                byte_offset += len(text[index].encode("utf-8"))
                index += 1
                column += 1
            surface = text[start_index:index]
            separator_count += 1
        elif ch.isdigit():
            kind = TextLexicalTokenKind.NUMBER
            rule_id = "number.ascii"
            saw_dot = False
            while index < len(text):
                current = text[index]
                if current.isdigit():
                    byte_offset += len(current.encode("utf-8"))
                    index += 1
                    column += 1
                    continue
                if (
                    not saw_dot
                    and current == "."
                    and index + 1 < len(text)
                    and text[index + 1].isdigit()
                ):
                    saw_dot = True
                    byte_offset += 1
                    index += 1
                    column += 1
                    continue
                break
            surface = text[start_index:index]
            number_count += 1
        elif _lexical_word_start(ch):
            kind = TextLexicalTokenKind.WORD
            rule_id = "word.utf8" if ord(ch) >= 128 else "word.ascii"
            while index < len(text) and _lexical_word_continue(text[index]):
                byte_offset += len(text[index].encode("utf-8"))
                index += 1
                column += 1
            surface = text[start_index:index]
            word_count += 1
        elif ch in _TEXT_LEXICAL_PUNCTUATION:
            kind = TextLexicalTokenKind.PUNCTUATION
            rule_id = "punct.ascii"
            surface = ch
            index += 1
            byte_offset += 1
            column += 1
            punctuation_count += 1
        else:
            kind = TextLexicalTokenKind.SYMBOL
            rule_id = "symbol.utf8" if ord(ch) >= 128 else "symbol.ascii"
            surface = ch
            index += 1
            byte_offset += len(ch.encode("utf-8"))
            column += 1
            symbol_count += 1

        token = _lexical_token(
            ordinal=len(tokens),
            kind=kind,
            start_byte=start_byte,
            surface=surface,
            line=start_line,
            column=start_column,
            rule_id=rule_id,
        )
        tokens.append(token)
        max_token_bytes = max(max_token_bytes, token.byte_length)
        record_rule(rule_id)

    lexical_diagnostics = list(diagnostics)
    lexical_diagnostics.append(
        DiagnosticRecord(
            code="HALA_TEXT_LEXICAL_TRACE_READY",
            severity=DiagnosticSeverity.INFO,
            message="rule lexical trace is ready for internal validation and benchmark comparison",
            context={"document_id": document_id, "token_count": len(tokens)},
        )
    )
    trace_id = f"{document_id}.lexical_trace"
    return TextLexicalTrace(
        trace_id=trace_id,
        document_id=document_id,
        asset_path=asset_path,
        scenario=scenario,
        workflow_lane=workflow_lane,
        benchmark_label=benchmark_label,
        promotion_target=promotion_target,
        rules_seen=tuple(rules_seen),
        tokens=tuple(tokens),
        token_count=len(tokens),
        word_count=word_count,
        number_count=number_count,
        punctuation_count=punctuation_count,
        symbol_count=symbol_count,
        separator_count=separator_count,
        line_count=_line_count(text),
        max_token_bytes=max_token_bytes,
        status=status,
        version_tag=version_tag,
        version_trace=tuple(dict(row) for row in version_trace),
        diagnostics=tuple(lexical_diagnostics),
    )


def read_text_lexical_trace(path: str | Path, *, document_id: Optional[str] = None) -> TextLexicalTrace:
    report = read_text_intake_report(path, document_id=document_id)
    return build_text_lexical_trace(
        report.normalized_text,
        document_id=report.document_id,
        asset_path=report.asset_path,
        workflow_lane="terminology_and_structure_parsing",
        status="internal_validation",
        diagnostics=report.diagnostics,
    )


def _append_unique_rule(rules: list[str], seen_rules: set[str], rule_id: str) -> None:
    normalized = str(rule_id).strip()
    if normalized and normalized not in seen_rules:
        seen_rules.add(normalized)
        rules.append(normalized)


def _append_diagnostic(
    diagnostics: list[DiagnosticRecord],
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    context: Mapping[str, Any],
) -> None:
    diagnostics.append(
        DiagnosticRecord(
            code=code,
            severity=severity,
            message=message,
            context=dict(context),
        )
    )


def _subword_is_delimiter(ch: str) -> bool:
    return ch in {"-", "_", "/", "'"}


def _subword_vocab_tokens_from_text(text: str) -> Tuple[str, ...]:
    tokens = []
    current = []
    for ch in text:
        if ch.isascii() and ch.isalnum():
            current.append(ch.lower())
        elif _subword_is_delimiter(ch) and current:
            continue
        elif current:
            tokens.append("".join(current))
            current = []
    if current:
        tokens.append("".join(current))
    return tuple(tokens)


def _subword_vocab_pieces_for_token(token: str) -> Tuple[str, ...]:
    if not token:
        return ()
    pieces = [token]
    if len(token) <= 4:
        return tuple(pieces)
    for piece_length in range(3, min(6, len(token) - 1) + 1):
        pieces.append(token[:piece_length])
        pieces.append(token[-piece_length:])
    return _ordered_unique(pieces)


@lru_cache(maxsize=1)
def _build_subword_vocabulary() -> Tuple[str, ...]:
    pieces = []

    def collect_text(text: str) -> None:
        for token in _subword_vocab_tokens_from_text(text):
            pieces.extend(_subword_vocab_pieces_for_token(token))

    for term in term_alias_glossary():
        collect_text(term.canonical_name)
        collect_text(term.primary_alias)
        collect_text(term.domain)
    for task in literature_parsing_task_sheet():
        collect_text(task.title)
        collect_text(task.input_object)
        collect_text(task.output_object)
        for output_name in task.required_outputs:
            collect_text(output_name)
    return _ordered_unique(pieces)


def _normalize_subword_surface(surface: str) -> Tuple[str, Tuple[int, ...]]:
    normalized = []
    mapping = []
    for index, ch in enumerate(surface):
        if not ch.isascii():
            return "", ()
        if ch.isalnum():
            normalized.append(ch.lower())
            mapping.append(index)
        elif _subword_is_delimiter(ch):
            continue
    return "".join(normalized), tuple(mapping)


def _subword_longest_match(vocabulary: Sequence[str], normalized: str, start: int) -> int:
    best_length = 0
    for piece in vocabulary:
        piece_length = len(piece)
        if piece_length <= best_length or start + piece_length > len(normalized):
            continue
        if normalized.startswith(piece, start):
            best_length = piece_length
    return best_length


def build_text_subword_tokenization(
    text: str,
    *,
    document_id: str = "text_document",
    workflow_lane: str = "terminology_and_structure_parsing",
    benchmark_label: str = "stable_subword_chain_and_coverage",
    promotion_target: str = "first_usable_capability",
    vocabulary_source: str = "frozen_task_and_term_seed",
    version_tag: str = TEXT_FOUNDATION_VERSION,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> TextSubwordTokenization:
    lexical_trace = build_text_lexical_trace(text, document_id=document_id)
    vocabulary = _build_subword_vocabulary()
    vocabulary_set = set(vocabulary)
    pieces = []
    rules_seen = []
    seen_rules: set[str] = set()
    subword_diagnostics = list(diagnostics)
    eligible_token_count = 0
    whole_token_count = 0
    split_token_count = 0
    fallback_token_count = 0
    max_subword_bytes = 0

    for rule_id in lexical_trace.rules_seen:
        _append_unique_rule(rules_seen, seen_rules, rule_id)

    def emit_piece(
        lexical_ordinal: int,
        kind: TextSubwordPieceKind,
        rule_id: str,
        surface: str,
        byte_offset: int,
    ) -> None:
        nonlocal max_subword_bytes
        byte_length = len(surface.encode("utf-8"))
        pieces.append(
            TextSubwordPiece(
                ordinal=len(pieces),
                lexical_ordinal=lexical_ordinal,
                kind=kind,
                byte_offset=byte_offset,
                byte_length=byte_length,
                rule_id=rule_id,
                surface=surface,
            )
        )
        max_subword_bytes = max(max_subword_bytes, byte_length)
        _append_unique_rule(rules_seen, seen_rules, rule_id)

    def emit_fallback(token: TextLexicalToken) -> int:
        local_piece_count = 0
        byte_offset = token.byte_offset
        for ch in token.surface:
            emit_piece(
                token.ordinal,
                TextSubwordPieceKind.FALLBACK,
                "subword.codepoint_fallback",
                ch,
                byte_offset,
            )
            byte_offset += len(ch.encode("utf-8"))
            local_piece_count += 1
        return local_piece_count

    for token in lexical_trace.tokens:
        if token.kind not in {TextLexicalTokenKind.WORD, TextLexicalTokenKind.NUMBER}:
            continue

        eligible_token_count += 1
        local_piece_count = 0
        used_fallback = False

        if token.kind is TextLexicalTokenKind.NUMBER:
            emit_piece(
                token.ordinal,
                TextSubwordPieceKind.NUMBER,
                "subword.number",
                token.surface,
                token.byte_offset,
            )
            local_piece_count = 1
        elif any(not ch.isascii() for ch in token.surface):
            used_fallback = True
            local_piece_count = emit_fallback(token)
        else:
            normalized, mapping = _normalize_subword_surface(token.surface)
            if not normalized:
                used_fallback = True
                local_piece_count = emit_fallback(token)
            elif normalized in vocabulary_set:
                emit_piece(
                    token.ordinal,
                    TextSubwordPieceKind.WHOLE,
                    "subword.whole",
                    token.surface,
                    token.byte_offset,
                )
                local_piece_count = 1
            else:
                start = 0
                while start < len(normalized):
                    match_length = _subword_longest_match(vocabulary, normalized, start)
                    if match_length > 0:
                        end = start + match_length
                        original_start = mapping[start]
                        original_end = mapping[end - 1] + 1
                        if start == 0:
                            kind = TextSubwordPieceKind.PREFIX
                            rule_id = "subword.prefix"
                        elif end == len(normalized):
                            kind = TextSubwordPieceKind.SUFFIX
                            rule_id = "subword.suffix"
                        else:
                            kind = TextSubwordPieceKind.INFIX
                            rule_id = "subword.infix"
                        emit_piece(
                            token.ordinal,
                            kind,
                            rule_id,
                            token.surface[original_start:original_end],
                            token.byte_offset + original_start,
                        )
                        start = end
                    else:
                        used_fallback = True
                        original_start = mapping[start]
                        emit_piece(
                            token.ordinal,
                            TextSubwordPieceKind.FALLBACK,
                            "subword.codepoint_fallback",
                            token.surface[original_start:original_start + 1],
                            token.byte_offset + original_start,
                        )
                        start += 1
                    local_piece_count += 1

        if local_piece_count == 1 and not used_fallback:
            whole_token_count += 1
        elif local_piece_count > 1:
            split_token_count += 1
        if used_fallback:
            fallback_token_count += 1

    subword_count = len(pieces)
    if eligible_token_count == 0:
        _append_diagnostic(
            subword_diagnostics,
            "HALA_TEXT_SUBWORD_NO_ELIGIBLE_TOKENS",
            DiagnosticSeverity.WARNING,
            "Subword benchmark found no lexical word or number tokens",
            {"document_id": document_id},
        )
        mean_subwords_per_token = 0.0
        coverage_ratio = 0.0
    else:
        mean_subwords_per_token = subword_count / eligible_token_count
        coverage_ratio = (eligible_token_count - fallback_token_count) / eligible_token_count

    if fallback_token_count > 0:
        _append_diagnostic(
            subword_diagnostics,
            "HALA_TEXT_SUBWORD_FALLBACK_USED",
            DiagnosticSeverity.WARNING,
            "Subword benchmark used codepoint fallback for uncovered lexical tokens",
            {"document_id": document_id},
        )
    _append_diagnostic(
        subword_diagnostics,
        "HALA_TEXT_SUBWORD_READY",
        DiagnosticSeverity.INFO,
        "Subword tokenization benchmark is ready for promotion review",
        {"document_id": document_id, "subword_count": subword_count},
    )

    return TextSubwordTokenization(
        benchmark_id=f"{document_id}.subword_benchmark",
        document_id=document_id,
        workflow_lane=workflow_lane,
        benchmark_label=benchmark_label,
        promotion_target=promotion_target,
        vocabulary_source=vocabulary_source,
        rules_seen=tuple(rules_seen),
        pieces=tuple(pieces),
        vocabulary_size=len(vocabulary),
        lexical_token_count=lexical_trace.token_count,
        eligible_token_count=eligible_token_count,
        whole_token_count=whole_token_count,
        split_token_count=split_token_count,
        fallback_token_count=fallback_token_count,
        subword_count=subword_count,
        max_subword_bytes=max_subword_bytes,
        mean_subwords_per_token=mean_subwords_per_token,
        coverage_ratio=coverage_ratio,
        version_tag=version_tag,
        diagnostics=tuple(subword_diagnostics),
    )


def read_text_subword_tokenization(path: str | Path, *, document_id: Optional[str] = None) -> TextSubwordTokenization:
    report = read_text_intake_report(path, document_id=document_id)
    return build_text_subword_tokenization(
        report.normalized_text,
        document_id=report.document_id,
        diagnostics=report.diagnostics,
    )


def _normalize_bm25_surface(surface: str) -> str:
    normalized = []
    for ch in surface:
        if not ch.isascii():
            normalized.append(ch)
        elif ch.isalnum() or ch in {"_", "'", "-", "/"}:
            normalized.append(ch.lower())
    return "".join(normalized)


def _coerce_retrieval_document(document: Any) -> TextRetrievalDocument:
    if isinstance(document, TextRetrievalDocument):
        return document
    if isinstance(document, TextIntakeReport):
        return TextRetrievalDocument(
            document_id=document.document_id,
            asset_path=document.asset_path,
            workflow_lane=document.workflow_lane,
            text=document.normalized_text,
        )
    if isinstance(document, TextCorpusCatalogEntry):
        report = scan_text_corpus_entry(document)
        return TextRetrievalDocument(
            document_id=document.corpus_id,
            asset_path=document.asset_path,
            workflow_lane=document.workflow_id,
            text=report.normalized_text,
        )
    if isinstance(document, Path):
        report = read_text_intake_report(document)
        return TextRetrievalDocument(
            document_id=report.document_id,
            asset_path=report.asset_path,
            workflow_lane=report.workflow_lane,
            text=report.normalized_text,
        )
    if isinstance(document, str):
        catalog_entry = next((item for item in text_corpus_catalog() if item.corpus_id == document), None)
        if catalog_entry is not None:
            report = scan_text_corpus_entry(catalog_entry)
            return TextRetrievalDocument(
                document_id=catalog_entry.corpus_id,
                asset_path=catalog_entry.asset_path,
                workflow_lane=catalog_entry.workflow_id,
                text=report.normalized_text,
            )
        report = read_text_intake_report(document)
        return TextRetrievalDocument(
            document_id=report.document_id,
            asset_path=report.asset_path,
            workflow_lane=report.workflow_lane,
            text=report.normalized_text,
        )
    if isinstance(document, Mapping):
        text_value = str(document.get("text", document.get("utf8_text", document.get("normalized_text", ""))))
        if not text_value:
            raise ValueError("retrieval document mappings require a non-empty text field")
        return TextRetrievalDocument(
            document_id=str(document.get("document_id", f"document_{id(document)}")),
            asset_path=str(document.get("asset_path", "")),
            workflow_lane=str(document.get("workflow_lane", "")),
            text=text_value,
        )
    raise TypeError(f"unsupported BM25 document input: {type(document)!r}")


def align_text_bm25_query(
    documents: Sequence[Any],
    query_text: str,
    *,
    alignment_id: str = "alignment.inverted_index_bm25",
    query_id: str = "query.bm25",
    workflow_lane: str = "semantic_modeling_and_knowledge_extraction",
    benchmark_label: str = "stable_inverted_index_and_bm25_alignment",
    promotion_target: str = "cross_module_coordination",
    vocabulary_source: str = "lexical_trace_and_formal_assets",
    bm25_k1: float = 1.2,
    bm25_b: float = 0.75,
    version_tag: str = TEXT_FOUNDATION_VERSION,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> TextBM25Alignment:
    if not documents:
        raise ValueError("align_text_bm25_query requires at least one document")

    retrieval_documents = tuple(_coerce_retrieval_document(document) for document in documents)
    bm25_diagnostics = list(diagnostics)
    rules_seen = []
    seen_rules: set[str] = set()
    indexed_document_ids = []
    indexed_document_id_set: set[str] = set()
    term_stats: Dict[str, Dict[str, Any]] = {}
    posting_rows = []
    document_states = []
    indexed_token_count = 0
    alignment_lane = workflow_lane
    mixed_lane_recorded = False

    _append_unique_rule(rules_seen, seen_rules, "bm25.index")

    for document_ordinal, document in enumerate(retrieval_documents):
        lexical_trace = build_text_lexical_trace(document.text, document_id=document.document_id)
        local_term_counts: Dict[str, int] = {}
        document_length = 0
        lane = document.workflow_lane or alignment_lane

        if document.document_id not in indexed_document_id_set:
            indexed_document_id_set.add(document.document_id)
            indexed_document_ids.append(document.document_id)

        if document_ordinal == 0:
            alignment_lane = lane or workflow_lane
        elif lane and lane != alignment_lane and not mixed_lane_recorded:
            mixed_lane_recorded = True
            _append_diagnostic(
                bm25_diagnostics,
                "HALA_TEXT_BM25_MIXED_WORKFLOW_LANES",
                DiagnosticSeverity.WARNING,
                "BM25 alignment is indexing documents from multiple workflow lanes",
                {"document_id": document.document_id},
            )

        for rule_id in lexical_trace.rules_seen:
            _append_unique_rule(rules_seen, seen_rules, rule_id)

        for token in lexical_trace.tokens:
            if token.kind not in {TextLexicalTokenKind.WORD, TextLexicalTokenKind.NUMBER}:
                continue
            normalized_term = _normalize_bm25_surface(token.surface)
            if not normalized_term:
                continue
            document_length += 1
            local_term_counts[normalized_term] = local_term_counts.get(normalized_term, 0) + 1
            stats = term_stats.get(normalized_term)
            if stats is None:
                stats = {
                    "ordinal": len(term_stats),
                    "document_frequency": 0,
                    "collection_frequency": 0,
                    "inverse_document_frequency": 0.0,
                }
                term_stats[normalized_term] = stats
            stats["collection_frequency"] += 1

        if document_length == 0:
            _append_diagnostic(
                bm25_diagnostics,
                "HALA_TEXT_BM25_EMPTY_DOCUMENT",
                DiagnosticSeverity.WARNING,
                "Indexed document produced no lexical word or number tokens for BM25",
                {"document_id": document.document_id},
            )

        document_states.append(
            {
                "document_id": document.document_id,
                "asset_path": document.asset_path,
                "workflow_lane": lane or alignment_lane,
                "document_length": document_length,
                "matched_query_term_count": 0,
                "score": 0.0,
            }
        )
        indexed_token_count += document_length

        for term, term_frequency in local_term_counts.items():
            term_stats[term]["document_frequency"] += 1
            posting_rows.append(
                {
                    "term": term,
                    "term_ordinal": term_stats[term]["ordinal"],
                    "document_ordinal": document_ordinal,
                    "document_id": document.document_id,
                    "term_frequency": term_frequency,
                }
            )

    average_document_length = indexed_token_count / len(retrieval_documents) if retrieval_documents else 0.0
    if average_document_length <= 0.0:
        average_document_length = 1.0

    if term_stats:
        _append_unique_rule(rules_seen, seen_rules, "bm25.idf")
    for stats in term_stats.values():
        document_frequency = stats["document_frequency"]
        if document_frequency > 0:
            stats["inverse_document_frequency"] = math.log(
                1.0 + ((len(retrieval_documents) - document_frequency + 0.5) / (document_frequency + 0.5))
            )

    query_trace = build_text_lexical_trace(query_text, document_id=query_id)
    for rule_id in query_trace.rules_seen:
        _append_unique_rule(rules_seen, seen_rules, rule_id)

    query_terms = []
    seen_query_terms: set[str] = set()
    for token in query_trace.tokens:
        if token.kind not in {TextLexicalTokenKind.WORD, TextLexicalTokenKind.NUMBER}:
            continue
        normalized_term = _normalize_bm25_surface(token.surface)
        if normalized_term and normalized_term not in seen_query_terms:
            seen_query_terms.add(normalized_term)
            query_terms.append(normalized_term)

    if not query_terms:
        raise ValueError("BM25 query produced no lexical word or number terms")

    _append_unique_rule(rules_seen, seen_rules, "bm25.query")
    postings_by_term: Dict[str, list[Mapping[str, Any]]] = {}
    for posting in posting_rows:
        postings_by_term.setdefault(str(posting["term"]), []).append(posting)

    for term in query_terms:
        stats = term_stats.get(term)
        if stats is None:
            _append_diagnostic(
                bm25_diagnostics,
                "HALA_TEXT_BM25_QUERY_OOV",
                DiagnosticSeverity.WARNING,
                "BM25 alignment query term is not present in the indexed collection",
                {"term": term},
            )
            continue

        for posting in postings_by_term.get(term, ()):
            state = document_states[int(posting["document_ordinal"])]
            term_frequency = int(posting["term_frequency"])
            document_length = float(state["document_length"])
            numerator = term_frequency * (bm25_k1 + 1.0)
            denominator = term_frequency + bm25_k1 * (
                1.0 - bm25_b + bm25_b * (document_length / average_document_length)
            )
            if denominator <= 0.0:
                continue
            state["score"] += stats["inverse_document_frequency"] * (numerator / denominator)
            state["matched_query_term_count"] += 1

    _append_unique_rule(rules_seen, seen_rules, "bm25.score")

    hits = [
        TextBM25Hit(
            ordinal=0,
            document_ordinal=document_ordinal,
            document_id=str(state["document_id"]),
            asset_path=str(state["asset_path"]),
            workflow_lane=str(state["workflow_lane"]),
            document_length=int(state["document_length"]),
            matched_query_term_count=int(state["matched_query_term_count"]),
            score=float(state["score"]),
        )
        for document_ordinal, state in enumerate(document_states)
        if float(state["score"]) > 0.0
    ]
    hits.sort(key=lambda item: (-item.score, item.document_id))
    hits = [
        TextBM25Hit(
            ordinal=hit_ordinal,
            document_ordinal=hit.document_ordinal,
            document_id=hit.document_id,
            asset_path=hit.asset_path,
            workflow_lane=hit.workflow_lane,
            document_length=hit.document_length,
            matched_query_term_count=hit.matched_query_term_count,
            score=hit.score,
        )
        for hit_ordinal, hit in enumerate(hits)
    ]

    if not hits:
        _append_diagnostic(
            bm25_diagnostics,
            "HALA_TEXT_BM25_NO_MATCHES",
            DiagnosticSeverity.WARNING,
            "BM25 alignment query did not match any indexed documents",
            {"query_id": query_id},
        )

    _append_diagnostic(
        bm25_diagnostics,
        "HALA_TEXT_BM25_READY",
        DiagnosticSeverity.INFO,
        "Inverted index and BM25 alignment are ready for cross-module coordination review",
        {"alignment_id": alignment_id, "matched_document_count": len(hits)},
    )

    terms = tuple(
        TextInvertedIndexTerm(
            ordinal=int(stats["ordinal"]),
            term=term,
            document_frequency=int(stats["document_frequency"]),
            collection_frequency=int(stats["collection_frequency"]),
            inverse_document_frequency=float(stats["inverse_document_frequency"]),
        )
        for term, stats in term_stats.items()
    )
    postings = tuple(
        TextInvertedIndexPosting(
            ordinal=ordinal,
            term_ordinal=int(posting["term_ordinal"]),
            document_ordinal=int(posting["document_ordinal"]),
            term=str(posting["term"]),
            document_id=str(posting["document_id"]),
            term_frequency=int(posting["term_frequency"]),
        )
        for ordinal, posting in enumerate(posting_rows)
    )

    return TextBM25Alignment(
        alignment_id=alignment_id,
        query_id=query_id,
        workflow_lane=alignment_lane or workflow_lane,
        benchmark_label=benchmark_label,
        promotion_target=promotion_target,
        vocabulary_source=vocabulary_source,
        indexed_document_ids=tuple(indexed_document_ids),
        query_terms=tuple(query_terms),
        rules_seen=tuple(rules_seen),
        terms=terms,
        postings=postings,
        hits=tuple(hits),
        document_count=len(retrieval_documents),
        indexed_token_count=indexed_token_count,
        vocabulary_size=len(terms),
        posting_count=len(postings),
        query_term_count=len(query_terms),
        matched_document_count=len(hits),
        average_document_length=average_document_length,
        bm25_k1=bm25_k1,
        bm25_b=bm25_b,
        best_score=hits[0].score if hits else 0.0,
        version_tag=version_tag,
        diagnostics=tuple(bm25_diagnostics),
    )


def _normalize_relation_phrase(surface: str) -> str:
    normalized, _ = _normalize_subword_surface(surface)
    return normalized


@lru_cache(maxsize=1)
def _relation_phrase_inventory() -> Tuple[Tuple[TermAliasRecord, str, str, int], ...]:
    phrases = []
    for term in term_alias_glossary():
        candidates = [("entity.canonical_name", term.canonical_name), ("entity.primary_alias", term.primary_alias)]
        candidates.extend(
            ("entity.alias_descriptor", str(alias.get("alias", "")))
            for alias in term.alias_descriptors
        )
        for rule_id, phrase in candidates:
            normalized = _normalize_relation_phrase(phrase)
            if normalized:
                phrases.append((term, rule_id, normalized, len(normalized)))
    return tuple(phrases)


def _relation_normalized_matches_tokens(
    normalized_phrase: str,
    tokens: Sequence[TextLexicalToken],
    word_positions: Sequence[int],
    start_word_pos: int,
) -> Optional[Tuple[int, int]]:
    phrase_offset = 0
    word_pos = start_word_pos
    while phrase_offset < len(normalized_phrase):
        if word_pos >= len(word_positions):
            return None
        token_normalized = _normalize_relation_phrase(tokens[word_positions[word_pos]].surface)
        if not token_normalized or not normalized_phrase.startswith(token_normalized, phrase_offset):
            return None
        phrase_offset += len(token_normalized)
        word_pos += 1
    return word_pos - 1, word_pos - start_word_pos


def _find_best_relation_entity(
    tokens: Sequence[TextLexicalToken],
    word_positions: Sequence[int],
    start_word_pos: int,
) -> Optional[Dict[str, Any]]:
    best_match = None
    for term, rule_id, normalized_phrase, phrase_length in _relation_phrase_inventory():
        match = _relation_normalized_matches_tokens(normalized_phrase, tokens, word_positions, start_word_pos)
        if match is None:
            continue
        end_word_pos, token_span = match
        if (
            best_match is None
            or token_span > best_match["token_span"]
            or (token_span == best_match["token_span"] and phrase_length > best_match["phrase_length"])
        ):
            best_match = {
                "term": term,
                "rule_id": rule_id,
                "start_word_pos": start_word_pos,
                "end_word_pos": end_word_pos,
                "start_token_index": word_positions[start_word_pos],
                "end_token_index": word_positions[end_word_pos],
                "token_span": token_span,
                "phrase_length": phrase_length,
            }
    return best_match


def _classify_relation_between_entities(
    tokens: Sequence[TextLexicalToken],
    head_end_token_index: int,
    tail_start_token_index: int,
) -> Optional[Tuple[str, str]]:
    if head_end_token_index >= tail_start_token_index:
        return None

    has_support = False
    has_after = False
    has_feeds = False
    has_links = False
    has_serves = False
    has_before = False

    for token in tokens[head_end_token_index + 1 : tail_start_token_index]:
        if token.kind is TextLexicalTokenKind.PUNCTUATION and token.surface in {".", "!", "?"}:
            return None
        if token.kind not in {TextLexicalTokenKind.WORD, TextLexicalTokenKind.NUMBER}:
            continue
        normalized = _normalize_relation_phrase(token.surface)
        if normalized in {"supports", "support"}:
            has_support = True
        elif normalized == "after":
            has_after = True
        elif normalized in {"feeds", "feed"}:
            has_feeds = True
        elif normalized in {"links", "link"}:
            has_links = True
        elif normalized in {"serves", "serve"}:
            has_serves = True
        elif normalized == "before":
            has_before = True

    if has_support and has_after:
        return "supports_after", "relation.supports_after"
    if has_feeds:
        return "feeds", "relation.feeds"
    if has_links:
        return "links", "relation.links"
    if has_support:
        return "supports", "relation.supports"
    if has_serves:
        return "serves", "relation.serves"
    if has_before:
        return "before", "relation.before"
    if has_after:
        return "after", "relation.after"
    return None


def _decode_utf8_span(utf8_bytes: bytes, start_byte: int, end_byte: int, *, trim: bool = False) -> str:
    if end_byte <= start_byte:
        return ""
    value = utf8_bytes[start_byte:end_byte].decode("utf-8", errors="replace")
    return value.strip() if trim else value


def seed_text_entity_relations(
    text: str,
    *,
    document_id: str = "text_document",
    workflow_lane: str = "semantic_modeling_and_knowledge_extraction",
    benchmark_label: str = "stable_relation_seed_and_connector_trace",
    promotion_target: str = "cross_module_coordination",
    vocabulary_source: str = "frozen_term_alias_glossary_and_lexical_trace",
    version_tag: str = TEXT_FOUNDATION_VERSION,
    diagnostics: Sequence[DiagnosticRecord] = (),
) -> TextRelationSeeding:
    lexical_trace = build_text_lexical_trace(text, document_id=document_id)
    relation_diagnostics = list(diagnostics)
    rules_seen = []
    seen_rules: set[str] = set()
    matched_term_ids = []
    matched_term_id_set: set[str] = set()
    utf8_bytes = text.encode("utf-8")

    for rule_id in lexical_trace.rules_seen:
        _append_unique_rule(rules_seen, seen_rules, rule_id)

    word_positions = [
        index
        for index, token in enumerate(lexical_trace.tokens)
        if token.kind in {TextLexicalTokenKind.WORD, TextLexicalTokenKind.NUMBER}
    ]
    if not word_positions:
        _append_diagnostic(
            relation_diagnostics,
            "HALA_TEXT_RELATION_SEED_NO_TOKENS",
            DiagnosticSeverity.WARNING,
            "Relation seeding found no lexical word or number tokens",
            {"document_id": document_id},
        )

    entity_states = []
    covered_token_count = 0
    word_index = 0
    while word_index < len(word_positions):
        match = _find_best_relation_entity(lexical_trace.tokens, word_positions, word_index)
        if match is None:
            word_index += 1
            continue
        entity_states.append(match)
        covered_token_count += match["end_word_pos"] - match["start_word_pos"] + 1
        term_id = match["term"].term_id
        if term_id not in matched_term_id_set:
            matched_term_id_set.add(term_id)
            matched_term_ids.append(term_id)
        _append_unique_rule(rules_seen, seen_rules, match["rule_id"])
        word_index = match["end_word_pos"] + 1

    entities = tuple(
        TextRelationSeedEntity(
            ordinal=ordinal,
            lexical_start_ordinal=lexical_trace.tokens[int(state["start_token_index"])].ordinal,
            lexical_end_ordinal=lexical_trace.tokens[int(state["end_token_index"])].ordinal,
            byte_offset=lexical_trace.tokens[int(state["start_token_index"])].byte_offset,
            byte_length=(
                lexical_trace.tokens[int(state["end_token_index"])].byte_offset
                + lexical_trace.tokens[int(state["end_token_index"])].byte_length
                - lexical_trace.tokens[int(state["start_token_index"])].byte_offset
            ),
            term_id=state["term"].term_id,
            term_domain=state["term"].domain,
            rule_id=str(state["rule_id"]),
            surface=_decode_utf8_span(
                utf8_bytes,
                lexical_trace.tokens[int(state["start_token_index"])].byte_offset,
                lexical_trace.tokens[int(state["end_token_index"])].byte_offset
                + lexical_trace.tokens[int(state["end_token_index"])].byte_length,
            ),
        )
        for ordinal, state in enumerate(entity_states)
    )

    if not entities:
        _append_diagnostic(
            relation_diagnostics,
            "HALA_TEXT_RELATION_SEED_NO_MATCHES",
            DiagnosticSeverity.WARNING,
            "Relation seeding found no glossary-backed entity matches",
            {"document_id": document_id},
        )

    relations = []
    for entity_ordinal in range(len(entity_states) - 1):
        head = entity_states[entity_ordinal]
        tail = entity_states[entity_ordinal + 1]
        classification = _classify_relation_between_entities(
            lexical_trace.tokens,
            int(head["end_token_index"]),
            int(tail["start_token_index"]),
        )
        if classification is None:
            continue
        relation_type, rule_id = classification
        head_token = lexical_trace.tokens[int(head["end_token_index"])]
        tail_token = lexical_trace.tokens[int(tail["start_token_index"])]
        byte_start = head_token.byte_offset + head_token.byte_length
        byte_end = tail_token.byte_offset
        relations.append(
            TextRelationSeed(
                ordinal=len(relations),
                head_entity_ordinal=entity_ordinal,
                tail_entity_ordinal=entity_ordinal + 1,
                byte_offset=byte_start,
                byte_length=max(byte_end - byte_start, 0),
                relation_type=relation_type,
                rule_id=rule_id,
                evidence_text=_decode_utf8_span(utf8_bytes, byte_start, byte_end, trim=True),
            )
        )
        _append_unique_rule(rules_seen, seen_rules, rule_id)

    if entities and not relations:
        _append_diagnostic(
            relation_diagnostics,
            "HALA_TEXT_RELATION_SEED_NO_CONNECTOR",
            DiagnosticSeverity.WARNING,
            "Glossary matches were found but no connector-based relation seed was emitted",
            {"document_id": document_id},
        )

    _append_diagnostic(
        relation_diagnostics,
        "HALA_TEXT_RELATION_SEED_READY",
        DiagnosticSeverity.INFO,
        "Glossary-backed relation seeding is ready for semantic modeling handoff review",
        {"document_id": document_id, "matched_entity_count": len(entities)},
    )

    return TextRelationSeeding(
        seeding_id=f"{document_id}.relation_seeding",
        document_id=document_id,
        workflow_lane=workflow_lane,
        benchmark_label=benchmark_label,
        promotion_target=promotion_target,
        vocabulary_source=vocabulary_source,
        matched_term_ids=tuple(matched_term_ids),
        rules_seen=tuple(rules_seen),
        entities=entities,
        relations=tuple(relations),
        lexical_token_count=lexical_trace.token_count,
        candidate_token_count=len(word_positions),
        matched_entity_count=len(entities),
        seeded_relation_count=len(relations),
        connector_relation_count=len(relations),
        glossary_coverage_ratio=(covered_token_count / len(word_positions)) if word_positions else 0.0,
        version_tag=version_tag,
        diagnostics=tuple(relation_diagnostics),
    )


def read_text_relation_seeding(path: str | Path, *, document_id: Optional[str] = None) -> TextRelationSeeding:
    report = read_text_intake_report(path, document_id=document_id)
    return seed_text_entity_relations(
        report.normalized_text,
        document_id=report.document_id,
        diagnostics=report.diagnostics,
    )


def scan_text_corpus_catalog(*, public_only: bool = True) -> Tuple[TextIntakeReport, ...]:
    reports = []
    for entry in text_corpus_catalog():
        if public_only and entry.status != "public":
            continue
        reports.append(read_text_intake_report(_resolve_asset_path(entry.asset_path), document_id=entry.corpus_id))
    return tuple(reports)


def scan_text_corpus_entry(entry: TextCorpusCatalogEntry | str) -> TextIntakeReport:
    if isinstance(entry, TextCorpusCatalogEntry):
        catalog_entry = entry
    else:
        catalog_entry = next(
            (item for item in text_corpus_catalog() if item.corpus_id == str(entry)),
            None,
        )
        if catalog_entry is None:
            raise KeyError(f"unknown text corpus catalog entry: {entry}")
    return read_text_intake_report(
        _resolve_asset_path(catalog_entry.asset_path),
        document_id=catalog_entry.corpus_id,
    )


@lru_cache(maxsize=1)
def _text_corpus_catalog_asset_entries() -> Tuple[TextCorpusCatalogEntry, ...]:
    rows = []
    for item in _load_jsonl("text_corpus_catalog.jsonl"):
        rows.append(
            TextCorpusCatalogEntry(
                corpus_id=str(item["corpus_id"]),
                display_name=str(item["display_name"]),
                asset_path=str(item["asset_path"]),
                format_kind=_format_kind(str(item["format_kind"])),
                encoding=_encoding_kind(str(item["encoding"])),
                commitment=_commitment_level(str(item.get("commitment", item.get("status", "public_mainline")))),
                language_hint=str(item.get("language_hint", "und")),
                scenario=str(item["scenario"]),
                source_type=str(item["source_type"]),
                workspace_object_kind=str(item["workspace_object_kind"]),
                workflow_id=str(item.get("workflow_id", "")),
                acceptance_case_id=str(item.get("acceptance_case_id", "")),
                project_space_family=str(item["project_space_family"]),
                workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
                acceptance_case_ids=tuple(str(name) for name in item.get("acceptance_case_ids", ())),
                metadata_fields=tuple(str(name) for name in item.get("metadata_fields", ())),
                status=str(item.get("status", "public")),
                integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
                workspace_views=tuple(str(name) for name in item.get("workspace_views", ())),
                reuse_targets=tuple(str(name) for name in item.get("reuse_targets", ())),
                comparison_group=str(item.get("comparison_group", "")),
                archive_policy=str(item.get("archive_policy", "")),
                version_tag=str(item.get("version_tag", "text-corpus-catalog.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                version_trace_count=int(item.get("version_trace_count", len(item.get("version_trace", ())))),
                diagnostic_trace_count=int(item.get("diagnostic_trace_count", len(item.get("diagnostics", ())))),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(rows)


@lru_cache(maxsize=1)
def text_corpus_catalog() -> Tuple[TextCorpusCatalogEntry, ...]:
    return _text_corpus_catalog_asset_entries()


@lru_cache(maxsize=1)
def _literature_parsing_task_asset_entries() -> Tuple[LiteratureParsingTask, ...]:
    rows = []
    for item in _load_jsonl("literature_parsing_tasks.jsonl"):
        rows.append(
            LiteratureParsingTask(
                task_id=str(item["task_id"]),
                title=str(item["title"]),
                scenario=str(item["scenario"]),
                primary_role=str(item["primary_role"]),
                input_object=str(item.get("input_object", "")),
                output_object=str(item.get("output_object", "")),
                workflow_id=str(item.get("workflow_id", "")),
                acceptance_case_id=str(item.get("acceptance_case_id", "")),
                asset_path=str(item.get("asset_path", "rsrc/hala-text/assets/literature_parsing_tasks.jsonl")),
                workspace_object_kind=str(item.get("workspace_object_kind", "literature_parsing_task_sheet")),
                commitment=_commitment_level(str(item.get("commitment", item.get("status", "public_mainline")))),
                input_corpus_ids=tuple(str(name) for name in item.get("input_corpus_ids", ())),
                required_outputs=tuple(str(name) for name in item.get("required_outputs", ())),
                workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
                scheduler_lane=str(item.get("scheduler_lane", "task_scheduler")),
                downstream_workflows=tuple(str(name) for name in item.get("downstream_workflows", ())),
                template_ids=tuple(str(name) for name in item.get("template_ids", ())),
                required_bridge_ids=tuple(str(name) for name in item.get("required_bridge_ids", ())),
                acceptance_case_ids=tuple(str(name) for name in item.get("acceptance_case_ids", ())),
                status=str(item.get("status", "public")),
                version_tag=str(item.get("version_tag", "literature-parsing-task-sheet.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                version_trace_count=int(item.get("version_trace_count", len(item.get("version_trace", ())))),
                diagnostic_trace_count=int(item.get("diagnostic_trace_count", len(item.get("diagnostics", ())))),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(rows)


@lru_cache(maxsize=1)
def literature_parsing_task_sheet() -> Tuple[LiteratureParsingTask, ...]:
    return _literature_parsing_task_asset_entries()


@lru_cache(maxsize=1)
def term_alias_glossary() -> Tuple[TermAliasRecord, ...]:
    rows = []
    for item in _load_jsonl("term_glossary_aliases.jsonl"):
        aliases = tuple(dict(alias) for alias in item.get("aliases", ()))
        alias_descriptors = tuple(
            dict(alias)
            for alias in item.get("alias_descriptors", aliases)
        )
        metadata = dict(item.get("metadata", {}))
        rows.append(
            TermAliasRecord(
                term_id=str(item["term_id"]),
                canonical_name=str(item["canonical_name"]),
                primary_alias=str(
                    item.get(
                        "primary_alias",
                        alias_descriptors[0]["alias"] if alias_descriptors else "",
                    )
                ),
                domain=str(item["domain"]),
                definition=str(item["definition"]),
                aliases=aliases,
                alias_descriptors=alias_descriptors,
                workspace_object_kind=str(
                    item.get("workspace_object_kind", metadata.get("workspace_object_kind", "term_alias_glossary"))
                ),
                provenance=str(item.get("provenance", metadata.get("provenance", ""))),
                asset_path=str(item.get("asset_path", "rsrc/hala-text/assets/term_glossary_aliases.jsonl")),
                revision=str(item.get("revision", metadata.get("revision", ""))),
                owner_workflows=tuple(
                    str(name)
                    for name in item.get("owner_workflows", metadata.get("owner_workflows", ()))
                ),
                lineage_tags=tuple(
                    str(name)
                    for name in item.get("lineage_tags", metadata.get("lineage_tags", ()))
                ),
                diagnostic_labels=tuple(
                    str(name)
                    for name in item.get("diagnostic_labels", metadata.get("diagnostic_labels", ()))
                ),
                metadata=metadata,
                status=str(item.get("status", "public")),
                alias_count=int(item.get("alias_count", len(aliases))),
                version_tag=str(item.get("version_tag", "term-alias-glossary.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                version_trace_count=int(item.get("version_trace_count", len(item.get("version_trace", ())))),
                diagnostic_trace_count=int(item.get("diagnostic_trace_count", len(item.get("diagnostics", ())))),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(rows)


@lru_cache(maxsize=1)
def entity_relation_sample_set() -> Tuple[EntityRelationSample, ...]:
    rows = []
    for item in _load_jsonl("entity_relation_samples.jsonl"):
        entities = tuple(dict(entity) for entity in item.get("entities", ()))
        relations = tuple(dict(relation) for relation in item.get("relations", ()))
        entity_ids = tuple(str(name) for name in item.get("entity_ids", _entity_ids(entities)))
        relation_ids = tuple(str(name) for name in item.get("relation_ids", _relation_ids(relations)))
        primary_relation = relations[0] if relations else {}
        rows.append(
            EntityRelationSample(
                sample_id=str(item["sample_id"]),
                scenario=str(item["scenario"]),
                source_corpus_id=str(item["source_corpus_id"]),
                text=str(item["text"]),
                head_term_id=str(
                    item.get(
                        "head_term_id",
                        next(
                            (
                                entity.get("canonical_term_id", "")
                                for entity in entities
                                if entity.get("entity_id") == primary_relation.get("head")
                            ),
                            "",
                        ),
                    )
                ),
                tail_term_id=str(
                    item.get(
                        "tail_term_id",
                        next(
                            (
                                entity.get("canonical_term_id", "")
                                for entity in entities
                                if entity.get("entity_id") == primary_relation.get("tail")
                            ),
                            "",
                        ),
                    )
                ),
                relation_type=str(item.get("relation_type", primary_relation.get("type", ""))),
                evidence_text=str(item.get("evidence_text", primary_relation.get("evidence", ""))),
                asset_path=str(item.get("asset_path", "rsrc/hala-text/assets/entity_relation_samples.jsonl")),
                workspace_object_kind=str(item.get("workspace_object_kind", "entity_relation_sample_set")),
                consumer_workflows=tuple(str(name) for name in item.get("consumer_workflows", ())),
                entities=entities,
                relations=relations,
                entity_ids=entity_ids,
                relation_ids=relation_ids,
                entity_count=int(item.get("entity_count", len(entity_ids))),
                relation_count=int(item.get("relation_count", len(relation_ids))),
                version_tag=str(item.get("version_tag", "entity-relation-samples.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                version_trace_count=int(item.get("version_trace_count", len(item.get("version_trace", ())))),
                diagnostic_trace_count=int(item.get("diagnostic_trace_count", len(item.get("diagnostics", ())))),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(rows)


@lru_cache(maxsize=1)
def text_rule_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    rows = []
    for item in _load_jsonl("rule_lexical_trace_samples.jsonl"):
        rows.append(
            TextLexicalTrace(
                trace_id=str(item["trace_id"]),
                document_id=str(item["document_id"]),
                asset_path=str(item.get("asset_path", "")),
                scenario=str(item.get("scenario", "")),
                workflow_lane=str(item.get("workflow_lane", "terminology_and_structure_parsing")),
                benchmark_label=str(item.get("benchmark_label", "stable_rule_chain_and_trace")),
                promotion_target=str(item.get("promotion_target", "first_usable_capability")),
                rules_seen=tuple(str(name) for name in item.get("rules_seen", ())),
                tokens=tuple(
                    TextLexicalToken(
                        ordinal=int(token["ordinal"]),
                        kind=TextLexicalTokenKind(str(token.get("kind", "unknown"))),
                        byte_offset=int(token.get("byte_offset", 0)),
                        byte_length=int(token.get("byte_length", 0)),
                        line=int(token.get("line", 1)),
                        column=int(token.get("column", 1)),
                        rule_id=str(token.get("rule_id", "")),
                        surface=str(token.get("surface", "")),
                    )
                    for token in item.get("tokens", ())
                ),
                token_count=int(item.get("token_count", 0)),
                word_count=int(item.get("word_count", 0)),
                number_count=int(item.get("number_count", 0)),
                punctuation_count=int(item.get("punctuation_count", 0)),
                symbol_count=int(item.get("symbol_count", 0)),
                separator_count=int(item.get("separator_count", 0)),
                line_count=int(item.get("line_count", 0)),
                max_token_bytes=int(item.get("max_token_bytes", 0)),
                status=str(item.get("status", "internal_validation")),
                version_tag=str(item.get("version_tag", "text-lexical-trace.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(rows)


@lru_cache(maxsize=1)
def _packet_visible_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    traces = text_rule_lexical_trace_samples()
    if not traces:
        return ()

    packet_trace_ids = _foundation_packet_lexical_trace_ids()
    if packet_trace_ids:
        selected, _missing = _select_named_subset(traces, packet_trace_ids, lambda trace: trace.trace_id)
        return selected or traces

    packet_case_ids = set(text_foundation_packet_acceptance_case_ids())
    supplemental_case_ids = {
        str(case_id) for case_id in _foundation_asset().get("supplemental_acceptance_case_ids", ())
    }
    visible_case_ids = packet_case_ids | supplemental_case_ids
    if not visible_case_ids:
        return traces

    visible_corpus_ids = set()
    for entry in text_corpus_catalog():
        case_ids = set(entry.acceptance_case_ids)
        if entry.acceptance_case_id:
            case_ids.add(entry.acceptance_case_id)
        if case_ids & visible_case_ids:
            visible_corpus_ids.add(entry.corpus_id)

    visible_traces = tuple(trace for trace in traces if trace.document_id in visible_corpus_ids)
    return visible_traces or traces


def text_acceptance_suite(*, public_only: bool = False) -> Tuple[TextAcceptanceCase, ...]:
    cases = []
    for item in _foundation_asset().get("acceptance_cases", ()):
        case = TextAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item.get("stage", TEXT_FOUNDATION_STAGE)),
            scenario=str(item["scenario"]),
            format_kind=_format_kind(str(item["format_kind"])),
            asset_path=str(item["asset_path"]),
            expected_encoding=_encoding_kind(str(item["expected_encoding"])),
            expected_record_count=int(item["expected_record_count"]),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            thresholds={str(key): float(value) for key, value in item.get("thresholds", {}).items()},
            public=bool(item.get("public", True)),
        )
        cases.append(case)
    if not public_only:
        return tuple(cases)
    selected, _missing = _select_named_subset(
        tuple(case for case in cases if case.public),
        _foundation_packet_acceptance_case_ids(),
        lambda case: case.case_id,
    )
    if selected:
        return selected
    return tuple(case for case in cases if case.public)


def run_text_acceptance_case(case: TextAcceptanceCase | str) -> TextAcceptanceCaseReport:
    if isinstance(case, TextAcceptanceCase):
        acceptance_case = case
    else:
        acceptance_case = next(
            (item for item in text_acceptance_suite(public_only=False) if item.case_id == str(case)),
            None,
        )
        if acceptance_case is None:
            raise KeyError(f"unknown text acceptance case: {case}")
    return _evaluate_acceptance_case(acceptance_case)


def _fallback_formal_objects() -> Tuple[TextFormalObject, ...]:
    integration_targets = tuple(str(name) for name in _foundation_asset().get("integration_targets", ()))
    return (
        TextFormalObject(
            object_id="text_intake_report",
            display_name="Text Intake Report",
            asset_path="rsrc/hala-text/assets/text_foundation_freeze.json",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "text_intake_and_encoding_governance",
                "semantic_modeling_and_knowledge_extraction",
            ),
            integration_targets=integration_targets,
        ),
        TextFormalObject(
            object_id="text_corpus_catalog",
            display_name="Text Corpus Catalog",
            asset_path="rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            integration_targets=integration_targets,
        ),
        TextFormalObject(
            object_id="literature_parsing_task_sheet",
            display_name="Literature Parsing Task Sheet",
            asset_path="rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            integration_targets=integration_targets,
        ),
        TextFormalObject(
            object_id="term_alias_glossary",
            display_name="Term Alias Glossary",
            asset_path="rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            integration_targets=integration_targets,
        ),
        TextFormalObject(
            object_id="entity_relation_sample_set",
            display_name="Entity Relation Sample Set",
            asset_path="rsrc/hala-text/assets/entity_relation_samples.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            integration_targets=integration_targets,
        ),
    )


@lru_cache(maxsize=1)
def text_formal_objects() -> Tuple[TextFormalObject, ...]:
    items = _foundation_asset().get("formal_objects", ())
    if not items:
        return _fallback_formal_objects()
    rows = []
    for item in items:
        rows.append(
            TextFormalObject(
                object_id=str(item["object_id"]),
                display_name=str(item["display_name"]),
                asset_path=str(item["asset_path"]),
                commitment=_commitment_level(str(item.get("commitment", "public_mainline"))),
                required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
                integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
                schema_version=int(item.get("schema_version", 1)),
                version_tag=str(item.get("version_tag", TEXT_FOUNDATION_VERSION)),
            )
        )
    return tuple(rows)


def _fallback_object_semantic_contracts() -> Tuple[TextObjectSemanticContract, ...]:
    return (
        TextObjectSemanticContract(
            object_id="text_intake_report",
            record_kind="text_intake_report",
            asset_path="rsrc/hala-text/assets/text_foundation_freeze.json",
            primary_key="document_id",
            field_names=_field_names_for_type(TextIntakeReport),
            integration_fields=(
                "document_id",
                "asset_path",
                "workspace_object_kind",
                "workflow_lane",
                "project_space_family",
                "integration_targets",
            ),
            trace_fields=(
                "version_tag",
                "metadata_fields",
                "metadata_declarations",
                "normalization_actions",
                "diagnostics",
            ),
            notes="Generated runtime report that freezes intake routing, normalized encoding state, and diagnostic semantics.",
        ),
        TextObjectSemanticContract(
            object_id="text_corpus_catalog",
            record_kind="text_corpus_catalog_entry",
            asset_path="rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            primary_key="corpus_id",
            field_names=_field_names_for_type(TextCorpusCatalogEntry),
            integration_fields=(
                "asset_path",
                "workspace_object_kind",
                "workflow_id",
                "workflow_lanes",
                "acceptance_case_id",
                "acceptance_case_ids",
                "project_space_family",
                "integration_targets",
                "workspace_views",
                "reuse_targets",
            ),
            trace_fields=(
                "metadata_fields",
                "version_tag",
                "version_trace",
                "version_trace_count",
                "diagnostic_trace_count",
                "diagnostics",
            ),
            notes="Workspace-facing corpus directory entry used for viewing, reuse, comparison, and archive workflows.",
        ),
        TextObjectSemanticContract(
            object_id="literature_parsing_task_sheet",
            record_kind="literature_parsing_task_sheet",
            asset_path="rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            primary_key="task_id",
            field_names=_field_names_for_type(LiteratureParsingTask),
            integration_fields=(
                "asset_path",
                "workspace_object_kind",
                "workflow_id",
                "workflow_lanes",
                "scheduler_lane",
                "downstream_workflows",
                "template_ids",
                "required_bridge_ids",
                "input_object",
                "output_object",
            ),
            trace_fields=(
                "acceptance_case_id",
                "acceptance_case_ids",
                "version_tag",
                "version_trace",
                "version_trace_count",
                "diagnostic_trace_count",
                "diagnostics",
            ),
            notes="Formal task object that anchors real literature and enterprise workflows onto frozen scheduler and template lanes.",
        ),
        TextObjectSemanticContract(
            object_id="term_alias_glossary",
            record_kind="term_alias_glossary",
            asset_path="rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            primary_key="term_id",
            field_names=_field_names_for_type(TermAliasRecord),
            integration_fields=(
                "workspace_object_kind",
                "provenance",
                "asset_path",
                "owner_workflows",
                "metadata",
            ),
            trace_fields=(
                "revision",
                "lineage_tags",
                "diagnostic_labels",
                "version_tag",
                "version_trace",
                "version_trace_count",
                "diagnostic_trace_count",
                "diagnostics",
            ),
            notes="Traceable terminology asset with explicit alias provenance, revision history, and diagnostic labels.",
        ),
        TextObjectSemanticContract(
            object_id="entity_relation_sample_set",
            record_kind="entity_relation_sample_set",
            asset_path="rsrc/hala-text/assets/entity_relation_samples.jsonl",
            primary_key="sample_id",
            field_names=_field_names_for_type(EntityRelationSample),
            integration_fields=(
                "asset_path",
                "workspace_object_kind",
                "source_corpus_id",
                "consumer_workflows",
            ),
            trace_fields=(
                "entity_ids",
                "relation_ids",
                "version_tag",
                "version_trace",
                "version_trace_count",
                "diagnostic_trace_count",
                "diagnostics",
            ),
            notes="Formal relation example object used by terminology parsing and semantic extraction without downstream renaming.",
        ),
    )


@lru_cache(maxsize=1)
def text_object_semantic_contracts() -> Tuple[TextObjectSemanticContract, ...]:
    items = _foundation_asset().get("object_semantic_contracts", ())
    if not items:
        return _fallback_object_semantic_contracts()
    rows = []
    for item in items:
        rows.append(
            TextObjectSemanticContract(
                object_id=str(item["object_id"]),
                record_kind=str(item["record_kind"]),
                asset_path=str(item["asset_path"]),
                primary_key=str(item["primary_key"]),
                field_names=tuple(str(name) for name in item.get("field_names", ())),
                integration_fields=tuple(str(name) for name in item.get("integration_fields", ())),
                trace_fields=tuple(str(name) for name in item.get("trace_fields", ())),
                notes=str(item.get("notes", "")),
                version_tag=str(item.get("version_tag", TEXT_FOUNDATION_VERSION)),
            )
        )
    return tuple(rows)


def _fallback_workflow_contracts() -> Tuple[TextWorkflowContract, ...]:
    return (
        TextWorkflowContract(
            workflow_id="text_intake_and_encoding_governance",
            display_name="Text Intake And Encoding Governance",
            required_objects=("text_intake_report", "text_corpus_catalog"),
            outputs=("text_intake_report", "text_corpus_catalog"),
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
        ),
        TextWorkflowContract(
            workflow_id="terminology_and_structure_parsing",
            display_name="Terminology And Structure Parsing",
            required_objects=(
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
            ),
            outputs=("term_alias_glossary", "entity_relation_sample_set"),
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
        ),
        TextWorkflowContract(
            workflow_id="semantic_modeling_and_knowledge_extraction",
            display_name="Semantic Modeling And Knowledge Extraction",
            required_objects=(
                "text_intake_report",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            outputs=("entity_relation_sample_set",),
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


@lru_cache(maxsize=1)
def text_workflow_contracts() -> Tuple[TextWorkflowContract, ...]:
    items = _foundation_asset().get("workflow_contracts", ())
    if not items:
        return _fallback_workflow_contracts()
    rows = []
    for item in items:
        rows.append(
            TextWorkflowContract(
                workflow_id=str(item["workflow_id"]),
                display_name=str(item["display_name"]),
                required_objects=tuple(str(name) for name in item.get("required_objects", ())),
                outputs=tuple(str(name) for name in item.get("outputs", ())),
                commitment=_commitment_level(str(item.get("commitment", "public_mainline"))),
            )
        )
    return tuple(rows)


def _fallback_acceptance_gates() -> Tuple[TextAcceptanceGate, ...]:
    return (
        TextAcceptanceGate(
            gate_id="gate.text.public_case_pass_ratio",
            dimension=TextGateDimension.PARSING_CORRECTNESS,
            metric_id="public_case_pass_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.public_encoding_variants",
            dimension=TextGateDimension.PARSING_CORRECTNESS,
            metric_id="public_encoding_variant_count",
            comparator=">=",
            threshold=4.0,
            unit="count",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.decoded_character_ratio",
            dimension=TextGateDimension.PARSING_CORRECTNESS,
            metric_id="min_decoded_character_ratio",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.control_code_residue",
            dimension=TextGateDimension.PARSING_CORRECTNESS,
            metric_id="max_control_code_residue",
            comparator="<=",
            threshold=0.0,
            unit="count",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.term_fields",
            dimension=TextGateDimension.RETRIEVAL_AND_EXTRACTION,
            metric_id="term_alias_field_completion",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=("rsrc/hala-text/assets/term_glossary_aliases.jsonl",),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.relation_fields",
            dimension=TextGateDimension.RETRIEVAL_AND_EXTRACTION,
            metric_id="relation_sample_field_completion",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=("rsrc/hala-text/assets/entity_relation_samples.jsonl",),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.task_sheet_fields",
            dimension=TextGateDimension.RETRIEVAL_AND_EXTRACTION,
            metric_id="task_sheet_field_completion",
            comparator=">=",
            threshold=1.0,
            unit="ratio",
            evidence_assets=("rsrc/hala-text/assets/literature_parsing_tasks.jsonl",),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.bytes_per_character",
            dimension=TextGateDimension.THROUGHPUT_AND_MEMORY,
            metric_id="max_normalized_bytes_per_character",
            comparator="<=",
            threshold=4.0,
            unit="ratio",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
        TextAcceptanceGate(
            gate_id="gate.text.metadata_overhead",
            dimension=TextGateDimension.THROUGHPUT_AND_MEMORY,
            metric_id="max_metadata_overhead_ratio",
            comparator="<=",
            threshold=0.2,
            unit="ratio",
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
        ),
    )


@lru_cache(maxsize=2)
def text_acceptance_gates(*, public_only: bool = True) -> Tuple[TextAcceptanceGate, ...]:
    items = _foundation_asset().get("acceptance_gates", ())
    if not items:
        return _fallback_acceptance_gates()
    rows = []
    for item in items:
        rows.append(
            TextAcceptanceGate(
                gate_id=str(item["gate_id"]),
                dimension=_gate_dimension(str(item["dimension"])),
                metric_id=str(item["metric_id"]),
                comparator=str(item["comparator"]),
                threshold=float(item["threshold"]),
                unit=str(item["unit"]),
                evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
            )
        )
    if not public_only:
        return tuple(rows)
    selected, _missing = _select_named_subset(
        rows,
        _foundation_packet_acceptance_gate_ids(),
        lambda gate: gate.gate_id,
    )
    if selected:
        return selected
    return tuple(
        gate
        for gate in rows
        if gate.gate_id in _TEXT_FOUNDATION_PACKET_ACCEPTANCE_GATE_IDS
    ) or tuple(rows)


def _fallback_template_assets() -> Tuple[TextTemplateAsset, ...]:
    return (
        TextTemplateAsset(
            template_id="template.review.txt",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="text_intake_and_encoding_governance",
            asset_path="rsrc/hala-text/corpora/research_review_utf8.txt",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="grobid_object_model_baseline",
        ),
        TextTemplateAsset(
            template_id="template.review.latin1.txt",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="text_intake_and_encoding_governance",
            asset_path="rsrc/hala-text/corpora/research_review_latin1.txt",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="grobid_object_model_baseline",
        ),
        TextTemplateAsset(
            template_id="template.enterprise.csv",
            scenario="enterprise_knowledge_base_construction",
            workflow_id="text_intake_and_encoding_governance",
            asset_path="rsrc/hala-text/corpora/enterprise_kb.csv",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="elasticsearch_interop_threshold",
        ),
        TextTemplateAsset(
            template_id="template.enterprise.cp1252.csv",
            scenario="enterprise_knowledge_base_construction",
            workflow_id="text_intake_and_encoding_governance",
            asset_path="rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="elasticsearch_interop_threshold",
        ),
        TextTemplateAsset(
            template_id="template.sections.jsonl",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="terminology_and_structure_parsing",
            asset_path="rsrc/hala-text/corpora/paper_sections.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="huggingface_workflow_reference",
        ),
        TextTemplateAsset(
            template_id="template.sections.utf16.jsonl",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="terminology_and_structure_parsing",
            asset_path="rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="huggingface_workflow_reference",
        ),
        TextTemplateAsset(
            template_id="template.jats.xml",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="terminology_and_structure_parsing",
            asset_path="rsrc/hala-text/corpora/jats_metadata.xml",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="grobid_object_model_baseline",
        ),
        TextTemplateAsset(
            template_id="template.tei.xml",
            scenario="scientific_literature_review_and_citation_analysis",
            workflow_id="terminology_and_structure_parsing",
            asset_path="rsrc/hala-text/corpora/tei_metadata.tei.xml",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="grobid_object_model_baseline",
        ),
    )


@lru_cache(maxsize=1)
def text_template_assets() -> Tuple[TextTemplateAsset, ...]:
    items = _foundation_asset().get("template_assets", ())
    if not items:
        return _fallback_template_assets()
    rows = []
    for item in items:
        rows.append(
            TextTemplateAsset(
                template_id=str(item["template_id"]),
                scenario=str(item["scenario"]),
                workflow_id=str(item["workflow_id"]),
                asset_path=str(item["asset_path"]),
                commitment=_commitment_level(str(item.get("commitment", "public_mainline"))),
                reference_profile=str(item["reference_profile"]),
            )
        )
    return tuple(rows)


def _fallback_runtime_bindings() -> Tuple[TextRuntimeBinding, ...]:
    return (
        TextRuntimeBinding(
            binding_id="runtime.error_model",
            shared_layer="unified_runtime_and_error_model",
            target="hala.core.foundation.DiagnosticRecord",
            status="required",
            diagnostic_label="runtime.error_model",
            notes="Text intake and acceptance diagnostics must reuse the shared runtime error object.",
        ),
        TextRuntimeBinding(
            binding_id="runtime.diagnostic_tags",
            shared_layer="unified_runtime_and_error_model",
            target="hala.core.foundation.DiagnosticSeverity",
            status="required",
            diagnostic_label="runtime.diagnostic_tags",
            notes="Text module diagnostics must stay on the shared diagnostic tag vocabulary.",
        ),
        TextRuntimeBinding(
            binding_id="memory.object_pool",
            shared_layer="allocator_and_object_pool",
            target="csrc/legacy/text/hala_text_intake.h reusable buffer contract",
            status="required",
            diagnostic_label="memory.object_pool",
            notes="Decoded text buffers and normalization caches must reuse the shared reusable buffer contract.",
        ),
        TextRuntimeBinding(
            binding_id="array.tensor_sparse_container",
            shared_layer="array_tensor_sparse_container",
            target="shared array and sparse container lane",
            status="required",
            diagnostic_label="array.tensor_sparse_container",
            notes="Record staging, term tables, and inverted-index preparation must avoid private container forks.",
        ),
        TextRuntimeBinding(
            binding_id="task_scheduler",
            shared_layer="task_scheduler",
            target="unified scheduler lanes",
            status="required",
            diagnostic_label="task_scheduler",
            notes="Batch intake, bridge imports, and lexical diagnostics must stay on unified scheduler lanes.",
        ),
    )


@lru_cache(maxsize=1)
def text_runtime_bindings() -> Tuple[TextRuntimeBinding, ...]:
    items = _foundation_asset().get("runtime_bindings", ())
    if not items:
        return _fallback_runtime_bindings()
    rows = []
    for item in items:
        rows.append(
            TextRuntimeBinding(
                binding_id=str(item["binding_id"]),
                shared_layer=str(item["shared_layer"]),
                target=str(item["target"]),
                status=str(item.get("status", "required")),
                diagnostic_label=str(item.get("diagnostic_label", item["binding_id"])),
                notes=str(item.get("notes", "")),
            )
        )
    return tuple(rows)


def _fallback_workflow_services() -> Tuple[TextWorkflowService, ...]:
    return (
        TextWorkflowService(
            workflow_id="text_intake_and_encoding_governance",
            status="public",
            entrypoints=("text_intake_report", "text_corpus_catalog"),
        ),
        TextWorkflowService(
            workflow_id="terminology_and_structure_parsing",
            status="public",
            entrypoints=("literature_parsing_task_sheet", "term_alias_glossary"),
        ),
        TextWorkflowService(
            workflow_id="semantic_modeling_and_knowledge_extraction",
            status="public",
            entrypoints=("text_intake_report", "term_alias_glossary", "entity_relation_sample_set"),
        ),
    )


@lru_cache(maxsize=1)
def text_workflow_services() -> Tuple[TextWorkflowService, ...]:
    items = _foundation_asset().get("workflows_served", ())
    if not items:
        return _fallback_workflow_services()
    rows = []
    for item in items:
        rows.append(
            TextWorkflowService(
                workflow_id=str(item.get("id", item.get("workflow_id", ""))),
                status=str(item.get("status", "public")),
                entrypoints=tuple(str(name) for name in item.get("entrypoints", ())),
            )
        )
    return tuple(rows)


def _fallback_shared_foundation_entries() -> Tuple[TextFoundationAlignmentEntry, ...]:
    return (
        TextFoundationAlignmentEntry(
            alignment_id="runtime_error_model",
            summary="hala.core.foundation.DiagnosticRecord",
        ),
        TextFoundationAlignmentEntry(
            alignment_id="allocator_and_object_pool",
            summary="csrc/legacy/text/hala_text_intake.h reusable buffer contract",
        ),
        TextFoundationAlignmentEntry(
            alignment_id="array_tensor_sparse_container",
            summary="record counting and inverted index staging must reuse shared containers",
        ),
        TextFoundationAlignmentEntry(
            alignment_id="numeric_special_core",
            summary="statistical estimation beyond heuristics must be upstreamed before expansion",
        ),
        TextFoundationAlignmentEntry(
            alignment_id="task_scheduler",
            summary="batch intake and encoding governance must stay on the unified scheduler lanes",
        ),
    )


@lru_cache(maxsize=1)
def text_shared_foundation_entries() -> Tuple[TextFoundationAlignmentEntry, ...]:
    items = _foundation_asset().get("shared_foundation_alignment", {})
    if not items:
        return _fallback_shared_foundation_entries()
    return tuple(
        TextFoundationAlignmentEntry(
            alignment_id=str(alignment_id),
            summary=str(summary),
        )
        for alignment_id, summary in dict(items).items()
    )


def _threshold_entries_from_mapping(
    mapping: Mapping[str, Mapping[str, Any]],
) -> Tuple[TextAcceptanceThresholdEntry, ...]:
    rows = []
    for profile_id, metrics in mapping.items():
        for metric_id, raw_value in dict(metrics).items():
            if isinstance(raw_value, (list, tuple)):
                values = tuple(str(value) for value in raw_value)
                rows.append(
                    TextAcceptanceThresholdEntry(
                        profile_id=str(profile_id),
                        metric_id=str(metric_id),
                        value_type="string_list",
                        comparator=_threshold_comparator(str(metric_id), values),
                        threshold=float(len(values)),
                        unit=_threshold_unit(str(metric_id), values),
                        values=values,
                    )
                )
            else:
                rows.append(
                    TextAcceptanceThresholdEntry(
                        profile_id=str(profile_id),
                        metric_id=str(metric_id),
                        value_type="numeric",
                        comparator=_threshold_comparator(str(metric_id), ()),
                        threshold=float(raw_value),
                        unit=_threshold_unit(str(metric_id), ()),
                        values=(),
                    )
                )
    return tuple(rows)


def _fallback_acceptance_threshold_entries() -> Tuple[TextAcceptanceThresholdEntry, ...]:
    return _threshold_entries_from_mapping(
        {
            "parsing_correctness": {
                "required_public_formats": ("txt", "csv", "jsonl"),
                "required_public_encodings": ("utf-8", "latin-1", "cp1252", "utf-16-le"),
                "min_public_encoding_variant_count": 4.0,
                "max_control_code_residue": 0.0,
                "min_decoded_character_ratio": 1.0,
            },
            "retrieval_and_extraction_effect": {
                "min_term_alias_field_completion": 1.0,
                "min_relation_sample_field_completion": 1.0,
                "min_task_sheet_field_completion": 1.0,
                "min_lexical_trace_field_completion": 1.0,
            },
            "throughput_and_memory_efficiency": {
                "max_normalized_bytes_per_character": 4.0,
                "max_metadata_overhead_ratio": 0.2,
            },
        }
    )


@lru_cache(maxsize=1)
def text_acceptance_threshold_entries() -> Tuple[TextAcceptanceThresholdEntry, ...]:
    items = _foundation_asset().get("acceptance_thresholds", {})
    if not items:
        return _fallback_acceptance_threshold_entries()
    return _threshold_entries_from_mapping(dict(items))


def _fallback_bridge_policy_entries() -> Tuple[TextBridgePolicyEntry, ...]:
    return (
        TextBridgePolicyEntry(
            policy_id="temporary_bridges_must_declare_scope",
            statement="Any PDF, EPUB, Office, or XML bridge must declare replacement scope inside the formal packet.",
        ),
        TextBridgePolicyEntry(
            policy_id="replacement_plan_required",
            statement="External bridge usage must carry an in-repo exit plan before first usable capability stage.",
        ),
        TextBridgePolicyEntry(
            policy_id="core_encoding_detection_stays_in_house",
            statement="Encoding detection and repair remain first-party implementations.",
        ),
    )


@lru_cache(maxsize=1)
def text_external_bridge_policy_entries() -> Tuple[TextBridgePolicyEntry, ...]:
    items = _foundation_asset().get("external_bridge_policy", {})
    if not items:
        return _fallback_bridge_policy_entries()
    return tuple(
        TextBridgePolicyEntry(
            policy_id=str(policy_id),
            statement=str(statement),
        )
        for policy_id, statement in dict(items).items()
    )


def text_foundation_packet_acceptance_case_ids() -> Tuple[str, ...]:
    return _foundation_packet_acceptance_case_ids()


def text_foundation_packet_acceptance_cases() -> Tuple[TextAcceptanceCase, ...]:
    selected, _missing = _select_named_subset(
        text_acceptance_suite(public_only=False),
        text_foundation_packet_acceptance_case_ids(),
        lambda case: case.case_id,
    )
    if selected:
        return selected
    return text_acceptance_suite(public_only=True)


def text_foundation_supplemental_acceptance_case_ids() -> Tuple[str, ...]:
    configured = _ordered_unique(
        str(name) for name in _foundation_asset().get("supplemental_acceptance_case_ids", ())
    )
    if configured:
        return configured
    packet_case_ids = set(text_foundation_packet_acceptance_case_ids())
    return tuple(
        case.case_id for case in text_acceptance_suite(public_only=False) if case.case_id not in packet_case_ids
    )


def text_foundation_supplemental_acceptance_cases() -> Tuple[TextAcceptanceCase, ...]:
    selected, _missing = _select_named_subset(
        text_acceptance_suite(public_only=False),
        text_foundation_supplemental_acceptance_case_ids(),
        lambda case: case.case_id,
    )
    return selected


def text_foundation_packet_acceptance_gate_ids() -> Tuple[str, ...]:
    return _foundation_packet_acceptance_gate_ids()


def text_foundation_packet_acceptance_gates() -> Tuple[TextAcceptanceGate, ...]:
    selected, _missing = _select_named_subset(
        text_acceptance_gates(public_only=False),
        text_foundation_packet_acceptance_gate_ids(),
        lambda gate: gate.gate_id,
    )
    if selected:
        return selected
    return text_acceptance_gates(public_only=True)


def text_foundation_supplemental_acceptance_gate_ids() -> Tuple[str, ...]:
    configured = _supplemental_acceptance_gate_ids()
    if configured:
        return configured
    packet_gate_ids = set(text_foundation_packet_acceptance_gate_ids())
    return tuple(
        gate.gate_id for gate in text_acceptance_gates(public_only=False) if gate.gate_id not in packet_gate_ids
    )


def text_foundation_supplemental_acceptance_gates() -> Tuple[TextAcceptanceGate, ...]:
    selected, _missing = _select_named_subset(
        text_acceptance_gates(public_only=False),
        text_foundation_supplemental_acceptance_gate_ids(),
        lambda gate: gate.gate_id,
    )
    return selected


def text_foundation_packet_lexical_trace_ids() -> Tuple[str, ...]:
    configured = _foundation_packet_lexical_trace_ids()
    if configured:
        return configured
    return tuple(trace.trace_id for trace in _packet_visible_lexical_trace_samples())


def text_foundation_packet_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    selected, _missing = _select_named_subset(
        text_rule_lexical_trace_samples(),
        text_foundation_packet_lexical_trace_ids(),
        lambda trace: trace.trace_id,
    )
    if selected:
        return selected
    return _packet_visible_lexical_trace_samples()


def text_foundation_supplemental_lexical_trace_ids() -> Tuple[str, ...]:
    configured = _ordered_unique(
        str(name) for name in _foundation_asset().get("supplemental_lexical_trace_ids", ())
    )
    if configured:
        return configured
    packet_trace_ids = set(text_foundation_packet_lexical_trace_ids())
    return tuple(
        trace.trace_id for trace in text_rule_lexical_trace_samples() if trace.trace_id not in packet_trace_ids
    )


def text_foundation_supplemental_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    selected, _missing = _select_named_subset(
        text_rule_lexical_trace_samples(),
        text_foundation_supplemental_lexical_trace_ids(),
        lambda trace: trace.trace_id,
    )
    return selected


@lru_cache(maxsize=1)
def text_hardware_evaluation_lanes() -> Tuple[str, ...]:
    lanes = tuple(str(name) for name in _foundation_asset().get("hardware_evaluation_lanes", ()))
    if lanes:
        return lanes
    return (
        "avx2_byte_clean_lane",
        "avx512_vector_match_lane",
        "gpu_encoder_retrieval_lane",
    )


def _fallback_capability_commitments() -> Tuple[TextCapabilityCommitment, ...]:
    return (
        TextCapabilityCommitment(
            capability_id="encoding_detection_and_repair",
            display_name="Encoding Detection And Repair",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=("text_intake_report", "text_corpus_catalog"),
            acceptance_gate_ids=(
                "gate.text.public_case_pass_ratio",
                "gate.text.public_encoding_variants",
                "gate.text.decoded_character_ratio",
                "gate.text.control_code_residue",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="frozen_public_mainline",
        ),
        TextCapabilityCommitment(
            capability_id="text_cleaning_and_utf8_normalization",
            display_name="Text Cleaning And UTF-8 Normalization",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=("text_intake_report", "text_corpus_catalog"),
            acceptance_gate_ids=(
                "gate.text.public_case_pass_ratio",
                "gate.text.bytes_per_character",
                "gate.text.metadata_overhead",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="frozen_public_mainline",
        ),
        TextCapabilityCommitment(
            capability_id="corpus_metadata_backbone",
            display_name="Corpus Metadata Backbone",
            commitment=TextCommitmentLevel.PUBLIC_MAINLINE,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=(
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            acceptance_gate_ids=(
                "gate.text.term_fields",
                "gate.text.relation_fields",
                "gate.text.task_sheet_fields",
                "gate.text.metadata_overhead",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="frozen_public_mainline",
        ),
        TextCapabilityCommitment(
            capability_id="rule_lexical_analysis",
            display_name="Rule Lexical Analysis",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=("term_alias_glossary", "entity_relation_sample_set"),
            acceptance_gate_ids=(
                "gate.text.lexical_trace_fields",
                "gate.text.term_fields",
                "gate.text.relation_fields",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="first_usable_capability",
        ),
        TextCapabilityCommitment(
            capability_id="subword_tokenization_and_benchmarking",
            display_name="Subword Tokenization And Benchmarking",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=(
                "text_intake_report",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
            ),
            acceptance_gate_ids=("gate.text.lexical_trace_fields", "gate.text.task_sheet_fields"),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="first_usable_capability",
        ),
        TextCapabilityCommitment(
            capability_id="entity_relation_seeding",
            display_name="Entity Relation Seeding",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=("term_alias_glossary", "entity_relation_sample_set"),
            acceptance_gate_ids=(
                "gate.text.lexical_trace_fields",
                "gate.text.term_fields",
                "gate.text.relation_fields",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="cross_module_coordination",
        ),
        TextCapabilityCommitment(
            capability_id="inverted_index_and_bm25_alignment",
            display_name="Inverted Index And BM25 Alignment",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            formal_objects=(
                "text_intake_report",
                "text_corpus_catalog",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            acceptance_gate_ids=(
                "gate.text.public_case_pass_ratio",
                "gate.text.term_fields",
                "gate.text.relation_fields",
                "gate.text.task_sheet_fields",
            ),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="cross_module_coordination",
        ),
        TextCapabilityCommitment(
            capability_id="pdf_epub_office_bridge_import",
            display_name="PDF EPUB Office Bridge Import",
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            stage=TEXT_FOUNDATION_STAGE,
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            formal_objects=("text_intake_report", "text_corpus_catalog"),
            acceptance_gate_ids=("gate.text.public_case_pass_ratio",),
            diagnostic_tags=("runtime.error_model", "runtime.diagnostic_tags"),
            promotion_target="first_party_replacement_required",
        ),
    )


@lru_cache(maxsize=1)
def text_capability_commitments() -> Tuple[TextCapabilityCommitment, ...]:
    items = _foundation_asset().get("capability_commitments", ())
    if not items:
        return _fallback_capability_commitments()
    rows = []
    for item in items:
        rows.append(
            TextCapabilityCommitment(
                capability_id=str(item["capability_id"]),
                display_name=str(item["display_name"]),
                commitment=_commitment_level(str(item.get("commitment", "public_mainline"))),
                stage=str(item.get("stage", TEXT_FOUNDATION_STAGE)),
                workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
                formal_objects=tuple(str(name) for name in item.get("formal_objects", ())),
                acceptance_gate_ids=tuple(str(name) for name in item.get("acceptance_gate_ids", ())),
                diagnostic_tags=tuple(str(name) for name in item.get("diagnostic_tags", ())),
                promotion_target=str(item.get("promotion_target", "")),
            )
        )
    return tuple(rows)


def _fallback_promotion_milestones() -> Tuple[TextPromotionMilestone, ...]:
    return (
        TextPromotionMilestone(
            milestone_id="promote.encoding_detection_and_repair.mainline",
            capability_id="encoding_detection_and_repair",
            current_stage=TEXT_FOUNDATION_STAGE,
            target_stage=TEXT_FOUNDATION_STAGE,
            owner_workflows=("text_intake_and_encoding_governance",),
            required_gate_ids=(
                "gate.text.public_case_pass_ratio",
                "gate.text.public_encoding_variants",
                "gate.text.decoded_character_ratio",
                "gate.text.control_code_residue",
            ),
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/research_review_latin1.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
            exit_criteria=(
                "Self-developed detector produces stable UTF-8, Latin-1, CP1252, and UTF-16 paths on frozen acceptance cases.",
                "All public intake formats remain available through unified runtime diagnostics and formal intake reports.",
            ),
        ),
        TextPromotionMilestone(
            milestone_id="promote.rule_lexical_analysis.mainline",
            capability_id="rule_lexical_analysis",
            current_stage=TEXT_FOUNDATION_STAGE,
            target_stage="first_usable_capability",
            owner_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_gate_ids=(
                "gate.text.lexical_trace_fields",
                "gate.text.term_fields",
                "gate.text.relation_fields",
            ),
            evidence_assets=(
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
                "rsrc/hala-text/corpora/tei_metadata.tei.xml",
            ),
            exit_criteria=(
                "Lexer chain emits stable diagnostic steps and traceable rule identifiers.",
                "Terminology and relation assets remain reproducible under shared error vocabulary and benchmark labels.",
            ),
        ),
        TextPromotionMilestone(
            milestone_id="promote.subword_tokenization_and_benchmarking.mainline",
            capability_id="subword_tokenization_and_benchmarking",
            current_stage=TEXT_FOUNDATION_STAGE,
            target_stage="first_usable_capability",
            owner_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_gate_ids=("gate.text.lexical_trace_fields", "gate.text.task_sheet_fields"),
            evidence_assets=(
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
                "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
            ),
            exit_criteria=(
                "Subword and tokenization benchmarks reuse the shared diagnostic vocabulary and lexical trace labels.",
                "Tokenizer failures explain themselves through the same exception language used by text intake and lexical tracing.",
            ),
        ),
        TextPromotionMilestone(
            milestone_id="promote.entity_relation_seeding.coord",
            capability_id="entity_relation_seeding",
            current_stage=TEXT_FOUNDATION_STAGE,
            target_stage="cross_module_coordination",
            owner_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_gate_ids=(
                "gate.text.lexical_trace_fields",
                "gate.text.term_fields",
                "gate.text.relation_fields",
            ),
            evidence_assets=(
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            ),
            exit_criteria=(
                "Glossary-backed entity matches remain reproducible under the frozen term and lexical trace surfaces.",
                "Connector relation rules preserve evidence text and formal term identifiers through semantic modeling handoff review.",
            ),
        ),
        TextPromotionMilestone(
            milestone_id="promote.inverted_index_and_bm25_alignment.coord",
            capability_id="inverted_index_and_bm25_alignment",
            current_stage=TEXT_FOUNDATION_STAGE,
            target_stage="cross_module_coordination",
            owner_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_gate_ids=(
                "gate.text.public_case_pass_ratio",
                "gate.text.term_fields",
                "gate.text.relation_fields",
                "gate.text.task_sheet_fields",
            ),
            evidence_assets=(
                "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            ),
            exit_criteria=(
                "BM25 and inverted-index planning stay attached to frozen intake objects and terminology workflows.",
                "No retrieval path requires format-specific temporary scripts outside the formal project assets.",
            ),
        ),
    )


@lru_cache(maxsize=1)
def text_promotion_milestones() -> Tuple[TextPromotionMilestone, ...]:
    items = _foundation_asset().get("promotion_milestones", ())
    if not items:
        return _fallback_promotion_milestones()
    rows = []
    for item in items:
        rows.append(
            TextPromotionMilestone(
                milestone_id=str(item["milestone_id"]),
                capability_id=str(item["capability_id"]),
                current_stage=str(item.get("current_stage", TEXT_FOUNDATION_STAGE)),
                target_stage=str(item["target_stage"]),
                owner_workflows=tuple(str(name) for name in item.get("owner_workflows", ())),
                required_gate_ids=tuple(str(name) for name in item.get("required_gate_ids", ())),
                evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
                exit_criteria=tuple(str(name) for name in item.get("exit_criteria", ())),
            )
        )
    return tuple(rows)


def _fallback_external_bridge_plans() -> Tuple[TextExternalBridgePlan, ...]:
    return (
        TextExternalBridgePlan(
            bridge_id="bridge.pdf_import",
            source_family="pdf",
            target_objects=("text_intake_report", "text_corpus_catalog"),
            workflow_lanes=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            scope="Metadata extraction and text-line recovery only; not a public canonical parser.",
            replacement_plan="Replace the bridge with a first-party PDF intake path before first usable capability stage ends.",
            exit_condition="Representative scholarly PDF samples can generate unified intake reports, visual previews, and database-consumable text without external parser dependence.",
            fallback_path="Keep PDF bridge off public mainline and emit scoped diagnostics when bridge-only behavior is used.",
            diagnostic_code="HALA_TEXT_BRIDGE_SCOPE_PDF",
        ),
        TextExternalBridgePlan(
            bridge_id="bridge.epub_import",
            source_family="epub",
            target_objects=("text_intake_report", "text_corpus_catalog"),
            workflow_lanes=("text_intake_and_encoding_governance",),
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            scope="Container unpacking and chapter text extraction for validation tasks only.",
            replacement_plan="Replace temporary EPUB bridge code with a first-party packaged-text intake reader before public commitment.",
            exit_condition="EPUB chapter streams enter the same intake, visualization, and project-space objects as TXT/CSV/JSONL without format-specific shell scripts.",
            fallback_path="Disable public export for bridge-only EPUB runs and record the replacement debt in diagnostics.",
            diagnostic_code="HALA_TEXT_BRIDGE_SCOPE_EPUB",
        ),
        TextExternalBridgePlan(
            bridge_id="bridge.office_import",
            source_family="office",
            target_objects=("text_intake_report", "text_corpus_catalog"),
            workflow_lanes=("text_intake_and_encoding_governance",),
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            scope="Office text bridge is limited to temporary validation of DOCX/PPTX extraction paths.",
            replacement_plan="Graduate to a first-party Office text extraction path only after metadata and text normalization match the formal intake object contract.",
            exit_condition="Office-derived text can feed the desktop shell, unified reports, and database consumers using the same formal object types as public text formats.",
            fallback_path="Report bridge dependency through runtime diagnostics and prevent bridge path from becoming a silent default.",
            diagnostic_code="HALA_TEXT_BRIDGE_SCOPE_OFFICE",
        ),
        TextExternalBridgePlan(
            bridge_id="bridge.xml_structure_probe",
            source_family="xml",
            target_objects=("text_intake_report", "text_corpus_catalog", "term_alias_glossary"),
            workflow_lanes=("terminology_and_structure_parsing",),
            commitment=TextCommitmentLevel.INTERNAL_VALIDATION,
            scope="XML/JATS/TEI probing is allowed for structure validation and metadata mapping during foundation freeze.",
            replacement_plan="Promote first-party XML structure walkers and object emitters before XML becomes a public mainline capability.",
            exit_condition="JATS/XML/TEI metadata, unit declarations, encoding declarations, and version traces are written directly into formal project objects without hidden bridge assumptions.",
            fallback_path="Limit XML bridge use to scoped internal validation and emit explicit bridge diagnostics on every task sheet that consumes it.",
            diagnostic_code="HALA_TEXT_BRIDGE_SCOPE_XML",
        ),
    )


@lru_cache(maxsize=1)
def text_external_bridge_plans() -> Tuple[TextExternalBridgePlan, ...]:
    items = _foundation_asset().get("external_bridge_plans", ())
    if not items:
        return _fallback_external_bridge_plans()
    rows = []
    for item in items:
        rows.append(
            TextExternalBridgePlan(
                bridge_id=str(item["bridge_id"]),
                source_family=str(item["source_family"]),
                target_objects=tuple(str(name) for name in item.get("target_objects", ())),
                workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
                commitment=_commitment_level(str(item.get("commitment", "internal_validation"))),
                scope=str(item["scope"]),
                replacement_plan=str(item["replacement_plan"]),
                exit_condition=str(item["exit_condition"]),
                fallback_path=str(item["fallback_path"]),
                diagnostic_code=str(item["diagnostic_code"]),
            )
        )
    return tuple(rows)


def _fallback_formal_asset_return_paths() -> Tuple[TextFormalAssetReturnPath, ...]:
    return (
        TextFormalAssetReturnPath(
            asset_id="text_intake_report",
            return_target="text_intake_report",
            source_workflows=(
                "text_intake_and_encoding_governance",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_stage=TEXT_FOUNDATION_STAGE,
        ),
        TextFormalAssetReturnPath(
            asset_id="text_corpus_catalog",
            return_target="text_corpus_catalog",
            source_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            required_stage=TEXT_FOUNDATION_STAGE,
        ),
        TextFormalAssetReturnPath(
            asset_id="literature_parsing_task_sheet",
            return_target="literature_parsing_task_sheet",
            source_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            required_stage=TEXT_FOUNDATION_STAGE,
        ),
        TextFormalAssetReturnPath(
            asset_id="term_alias_glossary",
            return_target="term_alias_glossary",
            source_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_stage=TEXT_FOUNDATION_STAGE,
        ),
        TextFormalAssetReturnPath(
            asset_id="entity_relation_sample_set",
            return_target="entity_relation_sample_set",
            source_workflows=(
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            required_stage=TEXT_FOUNDATION_STAGE,
        ),
    )


@lru_cache(maxsize=1)
def text_formal_asset_return_paths() -> Tuple[TextFormalAssetReturnPath, ...]:
    items = _foundation_asset().get("formal_asset_return_paths", ())
    if not items:
        return _fallback_formal_asset_return_paths()
    rows = []
    for item in items:
        rows.append(
            TextFormalAssetReturnPath(
                asset_id=str(item["asset_id"]),
                return_target=str(item["return_target"]),
                source_workflows=tuple(str(name) for name in item.get("source_workflows", ())),
                required_stage=str(item.get("required_stage", TEXT_FOUNDATION_STAGE)),
            )
        )
    return tuple(rows)


def _fallback_dependency_alignments() -> Tuple[TextDependencyAlignment, ...]:
    return (
        TextDependencyAlignment(
            relation_id="relation.workflow.text_intake",
            target_id="text_intake_and_encoding_governance",
            target_label="Text Intake And Encoding Governance",
            target_type="workflow",
            relation_kind="serves_workflow",
            status="frozen",
            contract_summary="Encoding detection, normalization, and formal intake reports are public inputs to the text intake and encoding governance lane.",
            evidence_assets=(
                "rsrc/hala-text/assets/text_foundation_freeze.json",
                "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            ),
            notes="This workflow owns the public TXT/CSV/JSONL intake promise.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.workflow.terminology",
            target_id="terminology_and_structure_parsing",
            target_label="Terminology And Structure Parsing",
            target_type="workflow",
            relation_kind="serves_workflow",
            status="frozen",
            contract_summary="The literature task sheet, glossary, lexical trace samples, and internal XML probes feed terminology and structure parsing without renaming formal objects.",
            evidence_assets=(
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            ),
            notes="Rule lexical analysis remains internal validation until first usable capability, but its output contract is frozen now.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.workflow.semantic_modeling",
            target_id="semantic_modeling_and_knowledge_extraction",
            target_label="Semantic Modeling And Knowledge Extraction",
            target_type="workflow",
            relation_kind="serves_workflow",
            status="frozen",
            contract_summary="Normalized intake reports, glossary records, and entity relation examples are frozen as the text-side handoff into semantic modeling and knowledge extraction.",
            evidence_assets=(
                "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            ),
            notes="This relation keeps BM25 and relation seeding attached to formal text assets.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.foundation.runtime",
            target_id="unified_runtime_and_error_model",
            target_label="Unified Runtime And Error Model",
            target_type="shared_layer",
            relation_kind="shared_foundation_dependency",
            status="frozen",
            contract_summary="Text intake, normalization, acceptance, and lexical diagnostics reuse the shared runtime diagnostic object and tag vocabulary.",
            evidence_assets=("rsrc/hala-text/assets/text_foundation_freeze.json",),
            notes="No second exception language is allowed for text failures.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.reference.huggingface",
            target_id="huggingface_workflow_reference",
            target_label="Hugging Face Transformers",
            target_type="reference_profile",
            relation_kind="workflow_reference_only",
            status="frozen",
            contract_summary="HaLa borrows workflow organization and migration checkpoints as a reference, but tokenization, encoding governance, and failure semantics remain first-party implementations.",
            evidence_assets=(
                "rsrc/hala-text/assets/text_foundation_freeze.json",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            ),
            notes="Reference only; not a shipping dependency.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.reference.grobid",
            target_id="grobid_object_model_baseline",
            target_label="GROBID",
            target_type="reference_profile",
            relation_kind="object_model_reference_only",
            status="frozen",
            contract_summary="GROBID informs scholarly object modeling, template asset design, and user-facing prompts, while XML/JATS/TEI handling remains scoped to first-party object emission and bridge exit plans.",
            evidence_assets=(
                "rsrc/hala-text/corpora/jats_metadata.xml",
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/corpora/tei_metadata.tei.xml",
            ),
            notes="Reference only; not a shipping dependency.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDependencyAlignment(
            relation_id="relation.reference.elasticsearch",
            target_id="elasticsearch_interop_threshold",
            target_label="Elasticsearch",
            target_type="reference_profile",
            relation_kind="capability_threshold_reference",
            status="frozen",
            contract_summary="Elasticsearch defines the capability floor for text interop, retrieval field completeness, and enterprise template compatibility.",
            evidence_assets=(
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            ),
            notes="Reference threshold only; not a runtime dependency.",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
    )


@lru_cache(maxsize=1)
def text_dependency_alignments() -> Tuple[TextDependencyAlignment, ...]:
    items = _foundation_asset().get("dependency_alignments", ())
    if not items:
        return _fallback_dependency_alignments()
    rows = []
    for item in items:
        rows.append(
            TextDependencyAlignment(
                relation_id=str(item["relation_id"]),
                target_id=str(item["target_id"]),
                target_label=str(item.get("target_label", item["target_id"])),
                target_type=str(item.get("target_type", "reference_profile")),
                relation_kind=str(item.get("relation_kind", "reference")),
                status=str(item.get("status", "frozen")),
                contract_summary=str(item.get("contract_summary", "")),
                evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
                notes=str(item.get("notes", "")),
                version_tag=str(item.get("version_tag", TEXT_FOUNDATION_VERSION)),
            )
        )
    return tuple(rows)


def _fallback_documentation_assets() -> Tuple[TextDocumentationAsset, ...]:
    return (
        TextDocumentationAsset(
            document_id="doc.text.foundation.freeze.packet",
            title="Text Foundation Freeze Packet",
            asset_path="rsrc/hala-text/assets/text_foundation_freeze.json",
            coverage_tags=("functionality", "performance", "diagnostics", "documentation", "templates", "public_samples"),
            primary_audience="module_integrator",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDocumentationAsset(
            document_id="doc.text.corpus.catalog",
            title="Text Corpus Catalog Asset",
            asset_path="rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            coverage_tags=("documentation", "public_samples"),
            primary_audience="workspace_user",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDocumentationAsset(
            document_id="doc.text.literature.tasks",
            title="Literature Parsing Task Sheet Asset",
            asset_path="rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            coverage_tags=("functionality", "documentation"),
            primary_audience="scientific_literature_computing_researcher",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDocumentationAsset(
            document_id="doc.text.lexical.trace.samples",
            title="Rule Lexical Trace Sample Asset",
            asset_path="rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            coverage_tags=("diagnostics", "templates"),
            primary_audience="nlp_algorithm_engineer",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDocumentationAsset(
            document_id="doc.text.acceptance.samples",
            title="Frozen Public Acceptance Sample Set",
            asset_path="rsrc/hala-text/corpora/paper_sections.jsonl",
            coverage_tags=("performance", "public_samples"),
            primary_audience="release_reviewer",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextDocumentationAsset(
            document_id="doc.text.tei.validation.sample",
            title="TEI Metadata XML Validation Sample",
            asset_path="rsrc/hala-text/corpora/tei_metadata.tei.xml",
            coverage_tags=("documentation", "templates"),
            primary_audience="scientific_literature_computing_researcher",
            status="frozen",
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
    )


@lru_cache(maxsize=1)
def text_documentation_assets() -> Tuple[TextDocumentationAsset, ...]:
    items = _foundation_asset().get("documentation_assets", ())
    if not items:
        return _fallback_documentation_assets()
    rows = []
    for item in items:
        rows.append(
            TextDocumentationAsset(
                document_id=str(item["document_id"]),
                title=str(item["title"]),
                asset_path=str(item["asset_path"]),
                coverage_tags=tuple(str(name) for name in item.get("coverage_tags", ())),
                primary_audience=str(item.get("primary_audience", "")),
                status=str(item.get("status", "frozen")),
                version_tag=str(item.get("version_tag", TEXT_FOUNDATION_VERSION)),
            )
        )
    return tuple(rows)


def _fallback_stage_checklist() -> Tuple[TextStageChecklistItem, ...]:
    return (
        TextStageChecklistItem(
            checklist_id="freeze.object_semantics",
            area="object_semantics",
            objective="Freeze formal object semantics before capability expansion.",
            deliverables=(
                "object_semantic_contracts",
                "text_intake_report",
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            completion_signal="Formal object names, semantic contract fields, metadata fields, and return paths match across packet, workspace entry, and native tables.",
            status="frozen",
            owner_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            evidence_assets=(
                "rsrc/hala-text/assets/text_foundation_freeze.json",
                "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            ),
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextStageChecklistItem(
            checklist_id="freeze.shared_foundation_bindings",
            area="shared_foundation",
            objective="Declare the shared runtime, memory, container, and scheduler reuse points inside the frozen packet.",
            deliverables=(
                "runtime_bindings",
                "capability_commitments",
                "dependency_alignments",
            ),
            completion_signal="Diagnostics, reusable buffers, and scheduler lanes point to shared foundations instead of private forks.",
            status="frozen",
            owner_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
            ),
            evidence_assets=("rsrc/hala-text/assets/text_foundation_freeze.json",),
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextStageChecklistItem(
            checklist_id="freeze.acceptance_samples",
            area="acceptance_samples",
            objective="Freeze correctness, retrieval, and performance evidence on public sample corpora before first usable capability work starts.",
            deliverables=(
                "acceptance_cases",
                "acceptance_gates",
                "text_corpus_catalog",
                "rule_lexical_trace_samples",
            ),
            completion_signal="Public TXT, CSV, JSONL cases and internal XML probes produce reproducible diagnostics and thresholds.",
            status="frozen",
            owner_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            evidence_assets=(
                "rsrc/hala-text/corpora/research_review_utf8.txt",
                "rsrc/hala-text/corpora/enterprise_kb.csv",
                "rsrc/hala-text/corpora/paper_sections.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
                "rsrc/hala-text/corpora/tei_metadata.tei.xml",
            ),
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
        TextStageChecklistItem(
            checklist_id="freeze.promotion_and_bridge_boundary",
            area="promotion_boundaries",
            objective="Freeze what is public now, what remains internal validation, and the explicit promotion or bridge exit conditions.",
            deliverables=(
                "capability_commitments",
                "promotion_milestones",
                "external_bridge_plans",
                "formal_asset_return_paths",
            ),
            completion_signal="Encoding detection and repair stay public mainline, rule lexical analysis stays internal validation, and every temporary bridge declares scope and exit criteria.",
            status="frozen",
            owner_workflows=(
                "text_intake_and_encoding_governance",
                "terminology_and_structure_parsing",
                "semantic_modeling_and_knowledge_extraction",
            ),
            evidence_assets=(
                "rsrc/hala-text/assets/text_foundation_freeze.json",
                "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
                "rsrc/hala-text/corpora/tei_metadata.tei.xml",
            ),
            version_tag=TEXT_FOUNDATION_VERSION,
        ),
    )


@lru_cache(maxsize=1)
def text_stage_checklist() -> Tuple[TextStageChecklistItem, ...]:
    items = _foundation_asset().get("stage_checklist", ())
    if not items:
        return _fallback_stage_checklist()
    rows = []
    for item in items:
        rows.append(
            TextStageChecklistItem(
                checklist_id=str(item["checklist_id"]),
                area=str(item["area"]),
                objective=str(item["objective"]),
                deliverables=tuple(str(name) for name in item.get("deliverables", ())),
                completion_signal=str(item.get("completion_signal", "")),
                status=str(item.get("status", "frozen")),
                owner_workflows=tuple(str(name) for name in item.get("owner_workflows", ())),
                evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
                version_tag=str(item.get("version_tag", TEXT_FOUNDATION_VERSION)),
            )
        )
    return tuple(rows)


def _stage_checklist_deliverable_inventory(
    *,
    frozen_object_ids: set[str],
    object_semantic_contracts: Sequence[TextObjectSemanticContract],
    runtime_bindings: Sequence[TextRuntimeBinding],
    capability_commitments: Sequence[TextCapabilityCommitment],
    dependency_alignments: Sequence[TextDependencyAlignment],
    acceptance_cases: Sequence[TextAcceptanceCase],
    acceptance_gates: Sequence[TextAcceptanceGate],
    lexical_trace_samples: Sequence[TextLexicalTrace],
    promotion_milestones: Sequence[TextPromotionMilestone],
    external_bridge_plans: Sequence[TextExternalBridgePlan],
    formal_asset_return_paths: Sequence[TextFormalAssetReturnPath],
) -> Dict[str, bool]:
    return {
        "object_semantic_contracts": bool(object_semantic_contracts),
        "text_intake_report": "text_intake_report" in frozen_object_ids,
        "text_corpus_catalog": "text_corpus_catalog" in frozen_object_ids,
        "literature_parsing_task_sheet": "literature_parsing_task_sheet" in frozen_object_ids,
        "term_alias_glossary": "term_alias_glossary" in frozen_object_ids,
        "entity_relation_sample_set": "entity_relation_sample_set" in frozen_object_ids,
        "runtime_bindings": bool(runtime_bindings),
        "capability_commitments": bool(capability_commitments),
        "dependency_alignments": bool(dependency_alignments),
        "acceptance_cases": bool(acceptance_cases),
        "acceptance_gates": bool(acceptance_gates),
        "rule_lexical_trace_samples": bool(lexical_trace_samples),
        "promotion_milestones": bool(promotion_milestones),
        "external_bridge_plans": bool(external_bridge_plans),
        "formal_asset_return_paths": bool(formal_asset_return_paths),
    }


@lru_cache(maxsize=1)
def _fallback_surface_mismatch_ids() -> Tuple[str, ...]:
    checks = (
        ("acceptance_gates", _fallback_acceptance_gates(), text_acceptance_gates(public_only=True)),
        ("template_assets", _fallback_template_assets(), text_template_assets()),
        ("runtime_bindings", _fallback_runtime_bindings(), text_runtime_bindings()),
        ("capability_commitments", _fallback_capability_commitments(), text_capability_commitments()),
        ("promotion_milestones", _fallback_promotion_milestones(), text_promotion_milestones()),
        ("external_bridge_plans", _fallback_external_bridge_plans(), text_external_bridge_plans()),
        ("dependency_alignments", _fallback_dependency_alignments(), text_dependency_alignments()),
        ("documentation_assets", _fallback_documentation_assets(), text_documentation_assets()),
        ("stage_checklist", _fallback_stage_checklist(), text_stage_checklist()),
    )
    return tuple(name for name, fallback_rows, asset_rows in checks if fallback_rows != asset_rows)


def _evaluate_acceptance_case(case: TextAcceptanceCase) -> TextAcceptanceCaseReport:
    report = read_text_intake_report(_resolve_asset_path(case.asset_path), document_id=case.case_id)
    decoded_character_ratio = _report_decoded_character_ratio(report)
    control_code_residue = _control_code_residue(report.normalized_text)
    normalized_bytes_per_character = (
        float(len(report.normalized_text.encode("utf-8")) / max(report.character_count, 1))
        if report.character_count
        else 0.0
    )
    metadata_overhead_ratio = _report_metadata_overhead_ratio(report)
    diagnostics = list(report.diagnostics)
    passed = True

    if not _format_matches(case.format_kind, report.format_kind):
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_FORMAT_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message=f"acceptance case {case.case_id} observed a different format than expected",
                context={
                    "expected_format": case.format_kind.value,
                    "observed_format": report.format_kind.value,
                },
            )
        )
    if not _encoding_matches(case.expected_encoding, report.source_encoding):
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_ENCODING_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message=f"acceptance case {case.case_id} observed a different encoding than expected",
                context={
                    "expected_encoding": case.expected_encoding.value,
                    "observed_encoding": report.source_encoding.value,
                },
            )
        )
    if report.record_count != case.expected_record_count:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_RECORD_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message=f"acceptance case {case.case_id} observed a different record count than expected",
                context={
                    "expected_record_count": case.expected_record_count,
                    "observed_record_count": report.record_count,
                },
            )
        )

    metric_values = {
        "min_character_count": float(report.character_count),
        "min_record_count": float(report.record_count),
        "min_decoded_character_ratio": float(decoded_character_ratio),
        "max_control_code_residue": float(control_code_residue),
        "max_normalized_bytes_per_character": float(normalized_bytes_per_character),
        "max_metadata_overhead_ratio": float(metadata_overhead_ratio),
    }
    for metric_id, threshold in case.thresholds.items():
        actual = metric_values.get(metric_id)
        if actual is None:
            continue
        comparator = ">=" if metric_id.startswith("min_") else "<="
        if not _metric_passes(comparator, actual, threshold):
            passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_ACCEPTANCE_THRESHOLD_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"acceptance case {case.case_id} failed threshold {metric_id}",
                    context={
                        "metric_id": metric_id,
                        "actual": actual,
                        "threshold": float(threshold),
                        "comparator": comparator,
                    },
                )
            )

    return TextAcceptanceCaseReport(
        case_id=case.case_id,
        asset_path=case.asset_path,
        expected_format=case.format_kind,
        observed_format=report.format_kind,
        expected_encoding=case.expected_encoding,
        observed_encoding=report.source_encoding,
        expected_record_count=case.expected_record_count,
        observed_record_count=report.record_count,
        character_count=report.character_count,
        decoded_character_ratio=decoded_character_ratio,
        control_code_residue=control_code_residue,
        normalized_bytes_per_character=normalized_bytes_per_character,
        metadata_overhead_ratio=metadata_overhead_ratio,
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


def text_evaluate_acceptance(*, public_only: bool = False) -> TextAcceptanceEvaluation:
    cases = text_acceptance_suite(public_only=public_only)
    gates = text_acceptance_gates(public_only=public_only)
    case_reports = tuple(_evaluate_acceptance_case(case) for case in cases)
    term_completion = _term_alias_field_completion(term_alias_glossary())
    relation_completion = _relation_sample_field_completion(entity_relation_sample_set())
    task_completion = _task_sheet_field_completion(literature_parsing_task_sheet())
    lexical_trace_completion = _lexical_trace_field_completion(text_rule_lexical_trace_samples())
    case_pass_ratio = (
        float(sum(1 for case in case_reports if case.passed) / len(case_reports))
        if case_reports
        else 0.0
    )
    metrics = {
        "public_case_pass_ratio": case_pass_ratio,
        "public_encoding_variant_count": _public_encoding_variant_count(cases, case_reports),
        "min_decoded_character_ratio": (
            min(case.decoded_character_ratio for case in case_reports) if case_reports else 0.0
        ),
        "max_control_code_residue": (
            max(float(case.control_code_residue) for case in case_reports) if case_reports else 0.0
        ),
        "term_alias_field_completion": term_completion,
        "relation_sample_field_completion": relation_completion,
        "task_sheet_field_completion": task_completion,
        "lexical_trace_field_completion": lexical_trace_completion,
        "max_normalized_bytes_per_character": (
            max(case.normalized_bytes_per_character for case in case_reports) if case_reports else 0.0
        ),
        "max_metadata_overhead_ratio": (
            max(case.metadata_overhead_ratio for case in case_reports) if case_reports else 0.0
        ),
    }
    diagnostics = []
    failing_gate_ids = []
    gate_reports = []
    for gate in gates:
        actual = metrics.get(gate.metric_id)
        if actual is None:
            failing_gate_ids.append(gate.gate_id)
            gate_reports.append(
                TextAcceptanceGateReport(
                    gate_id=gate.gate_id,
                    dimension=gate.dimension,
                    metric_id=gate.metric_id,
                    comparator=gate.comparator,
                    threshold=gate.threshold,
                    measured_value=None,
                    unit=gate.unit,
                    passed=False,
                    evidence_assets=gate.evidence_assets,
                )
            )
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_ACCEPTANCE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"missing acceptance metric: {gate.metric_id}",
                    context={"gate_id": gate.gate_id},
                )
            )
            continue
        passed = _metric_passes(gate.comparator, float(actual), gate.threshold)
        gate_reports.append(
            TextAcceptanceGateReport(
                gate_id=gate.gate_id,
                dimension=gate.dimension,
                metric_id=gate.metric_id,
                comparator=gate.comparator,
                threshold=gate.threshold,
                measured_value=float(actual),
                unit=gate.unit,
                passed=passed,
                evidence_assets=gate.evidence_assets,
            )
        )
        if not passed:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"text foundation acceptance gate {gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": float(actual),
                        "threshold": gate.threshold,
                        "comparator": gate.comparator,
                    },
                )
            )
    if not failing_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_GATE_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="text foundation acceptance gates satisfied",
                context={"gate_count": len(gates)},
            )
        )
    return TextAcceptanceEvaluation(
        metrics=metrics,
        case_reports=case_reports,
        gate_reports=tuple(gate_reports),
        passed=not failing_gate_ids,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


def _workspace_acceptance_evaluation() -> TextAcceptanceEvaluation:
    public_evaluation = text_evaluate_acceptance(public_only=True)
    selected_gate_ids = _ordered_unique(
        (
            *_foundation_packet_acceptance_gate_ids(),
            *_supplemental_acceptance_gate_ids(),
        )
    )
    selected_gates, missing_gate_ids = _select_named_subset(
        text_acceptance_gates(public_only=False),
        selected_gate_ids,
        lambda gate: gate.gate_id,
    )
    if not selected_gates:
        return public_evaluation

    diagnostics = []
    failing_gate_ids = []
    gate_reports = []
    for gate in selected_gates:
        actual = public_evaluation.metrics.get(gate.metric_id)
        if actual is None:
            failing_gate_ids.append(gate.gate_id)
            gate_reports.append(
                TextAcceptanceGateReport(
                    gate_id=gate.gate_id,
                    dimension=gate.dimension,
                    metric_id=gate.metric_id,
                    comparator=gate.comparator,
                    threshold=gate.threshold,
                    measured_value=None,
                    unit=gate.unit,
                    passed=False,
                    evidence_assets=gate.evidence_assets,
                )
            )
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_ACCEPTANCE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"missing acceptance metric: {gate.metric_id}",
                    context={"gate_id": gate.gate_id},
                )
            )
            continue

        passed = _metric_passes(gate.comparator, float(actual), gate.threshold)
        gate_reports.append(
            TextAcceptanceGateReport(
                gate_id=gate.gate_id,
                dimension=gate.dimension,
                metric_id=gate.metric_id,
                comparator=gate.comparator,
                threshold=gate.threshold,
                measured_value=float(actual),
                unit=gate.unit,
                passed=passed,
                evidence_assets=gate.evidence_assets,
            )
        )
        if not passed:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"text foundation acceptance gate {gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "actual": float(actual),
                        "threshold": gate.threshold,
                        "comparator": gate.comparator,
                    },
                )
            )

    if missing_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_WORKSPACE_ACCEPTANCE_GATE_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="workspace acceptance view references supplemental gate identifiers that are not defined",
                context={"missing_gate_ids": missing_gate_ids},
            )
        )
    elif not failing_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_GATE_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="text foundation acceptance gates satisfied",
                context={"gate_count": len(selected_gates)},
            )
        )

    return TextAcceptanceEvaluation(
        metrics=public_evaluation.metrics,
        case_reports=public_evaluation.case_reports,
        gate_reports=tuple(gate_reports),
        passed=not failing_gate_ids and not missing_gate_ids,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


def text_foundation_packet() -> TextFoundationPacket:
    asset = _foundation_asset()
    surface_packet = python_surface_backend_packet("text", _TEXT_PUBLIC_OPERATIONS)
    diagnostics = list(surface_packet.diagnostics)
    missing_assets = [path for path in asset.get("asset_paths", ()) if not _resolve_asset_path(str(path)).exists()]
    fallback_mismatch_ids = _fallback_surface_mismatch_ids()
    workflow_services = text_workflow_services()
    runtime_bindings = text_runtime_bindings()
    shared_foundation_entries = text_shared_foundation_entries()
    acceptance_threshold_entries = text_acceptance_threshold_entries()
    formal_objects = text_formal_objects()
    object_semantic_contracts = text_object_semantic_contracts()
    workflows = text_workflow_contracts()
    capability_commitments = text_capability_commitments()
    promotion_milestones = text_promotion_milestones()
    external_bridge_plans = text_external_bridge_plans()
    external_bridge_policy_entries = text_external_bridge_policy_entries()
    formal_asset_return_paths = text_formal_asset_return_paths()
    dependency_alignments = text_dependency_alignments()
    documentation_assets = text_documentation_assets()
    stage_checklist = text_stage_checklist()
    all_lexical_trace_samples = text_rule_lexical_trace_samples()
    lexical_trace_samples = text_foundation_packet_lexical_trace_samples()
    hardware_evaluation_lanes = text_hardware_evaluation_lanes()
    packet_acceptance_case_ids = text_foundation_packet_acceptance_case_ids()
    packet_acceptance_gate_ids = text_foundation_packet_acceptance_gate_ids()
    packet_lexical_trace_ids = text_foundation_packet_lexical_trace_ids()
    packet_acceptance_cases = text_foundation_packet_acceptance_cases()
    packet_acceptance_gates = text_foundation_packet_acceptance_gates()
    supplemental_acceptance_cases = text_foundation_supplemental_acceptance_cases()
    supplemental_acceptance_gates = text_foundation_supplemental_acceptance_gates()
    supplemental_lexical_trace_samples = text_foundation_supplemental_lexical_trace_samples()
    full_acceptance_cases = text_acceptance_suite(public_only=False)
    full_acceptance_gates = text_acceptance_gates(public_only=False)
    reference_profiles = tuple(
        str(name)
        for name in asset.get(
            "reference_profiles",
            (
                "huggingface_workflow_reference",
                "grobid_object_model_baseline",
                "elasticsearch_interop_threshold",
            ),
        )
    )
    workflow_ids = {workflow.workflow_id for workflow in workflows}
    shared_layer_ids = {binding.shared_layer for binding in runtime_bindings}
    packet_case_ids = {case.case_id for case in packet_acceptance_cases}
    packet_gate_ids = {gate.gate_id for gate in packet_acceptance_gates}
    frozen_object_ids = {item.object_id for item in formal_objects}
    object_contract_ids = {item.object_id for item in object_semantic_contracts}
    public_capability_ids = {str(name) for name in asset.get("public_capabilities", ())}
    internal_validation_capability_ids = {
        str(name) for name in asset.get("internal_validation_only_capabilities", ())
    }
    supplemental_case_ids = text_foundation_supplemental_acceptance_case_ids()
    supplemental_gate_ids = text_foundation_supplemental_acceptance_gate_ids()
    supplemental_trace_ids = text_foundation_supplemental_lexical_trace_ids()
    if missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="One or more text foundation assets are missing",
                context={"missing_assets": missing_assets},
            )
        )
    if fallback_mismatch_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_FALLBACK_SURFACE_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation fallback tables drift from the frozen asset payload",
                context={"table_ids": list(fallback_mismatch_ids)},
            )
        )
    if not surface_packet.native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_FOUNDATION_NATIVE_PENDING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation contracts are frozen but native intake acceleration is not loaded",
                context={"integration_targets": list(asset.get("integration_targets", ()))},
            )
        )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_TEXT_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="text foundation contracts are aligned with runtime diagnostics, formal assets, and acceptance gates",
            context={
                "runtime_alignment": list(asset.get("shared_foundation_alignment", {}).keys()),
                "runtime_bindings": [item.binding_id for item in runtime_bindings],
                "public_capabilities": list(asset.get("public_capabilities", ())),
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_TEXT_EXTERNAL_BRIDGE_SCOPED",
            severity=DiagnosticSeverity.INFO,
            message="PDF, EPUB, Office, and XML bridges remain limited to scoped internal validation until first-party paths graduate",
            context={"bridge_policy": dict(asset.get("external_bridge_policy", {}))},
        )
    )
    for commitment in capability_commitments:
        if commitment.commitment is TextCommitmentLevel.PUBLIC_MAINLINE:
            expected_surface = public_capability_ids
            expected_surface_name = "public_capabilities"
        else:
            expected_surface = internal_validation_capability_ids
            expected_surface_name = "internal_validation_only_capabilities"
        if commitment.capability_id not in expected_surface:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_CAPABILITY_SURFACE_BOUNDARY_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="top-level capability surface is missing a frozen capability commitment identifier",
                    context={
                        "capability_id": commitment.capability_id,
                        "surface": expected_surface_name,
                    },
                )
            )
    if supplemental_case_ids or supplemental_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_PACKET_BOUNDARY",
                severity=DiagnosticSeverity.INFO,
                message="text foundation packet exposes the frozen public acceptance subset while retaining supplemental audit cases and gates in the asset inventory",
                context={
                    "packet_case_ids": list(packet_acceptance_case_ids),
                    "packet_gate_ids": list(packet_acceptance_gate_ids),
                    "supplemental_case_ids": list(supplemental_case_ids),
                    "supplemental_gate_ids": list(supplemental_gate_ids),
                },
            )
        )
    if supplemental_trace_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_LEXICAL_TRACE_PACKET_BOUNDARY",
                severity=DiagnosticSeverity.INFO,
                message="text foundation packet keeps supplemental lexical trace samples in the asset inventory while exposing the promotion review subset on the packet surface",
                context={
                    "packet_trace_ids": list(packet_lexical_trace_ids),
                    "supplemental_trace_ids": list(supplemental_trace_ids),
                },
            )
        )
    if not capability_commitments:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_CAPABILITY_COMMITMENTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing capability commitment records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not promotion_milestones:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_PROMOTION_MILESTONES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing promotion milestone records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not external_bridge_plans:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_BRIDGE_PLANS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing external bridge plan records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not lexical_trace_samples:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_LEXICAL_TRACE_SAMPLES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing rule lexical trace samples for the internal validation lane",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not dependency_alignments:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_DEPENDENCY_ALIGNMENTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing dependency alignment records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not documentation_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_DOCUMENTATION_ASSETS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing documentation asset records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not stage_checklist:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_STAGE_CHECKLIST_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing stage checklist records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not object_semantic_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_OBJECT_SEMANTICS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing explicit object semantic contracts",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    missing_object_contracts = tuple(sorted(frozen_object_ids - object_contract_ids))
    unexpected_object_contracts = tuple(sorted(object_contract_ids - frozen_object_ids))
    if missing_object_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_OBJECT_SEMANTIC_CONTRACT_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more frozen formal objects do not have an explicit semantic contract",
                context={"missing_object_ids": missing_object_contracts},
            )
        )
    if unexpected_object_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_OBJECT_SEMANTIC_CONTRACT_UNKNOWN",
                severity=DiagnosticSeverity.WARNING,
                message="object semantic contracts reference unknown formal objects",
                context={"unexpected_object_ids": unexpected_object_contracts},
            )
        )
    expected_object_fields = {
        "text_intake_report": _field_names_for_type(TextIntakeReport),
        "text_corpus_catalog": _field_names_for_type(TextCorpusCatalogEntry),
        "literature_parsing_task_sheet": _field_names_for_type(LiteratureParsingTask),
        "term_alias_glossary": _field_names_for_type(TermAliasRecord),
        "entity_relation_sample_set": _field_names_for_type(EntityRelationSample),
    }
    observed_asset_fields = {
        "text_corpus_catalog": _jsonl_field_names("text_corpus_catalog.jsonl"),
        "literature_parsing_task_sheet": _jsonl_field_names("literature_parsing_tasks.jsonl"),
        "term_alias_glossary": _jsonl_field_names("term_glossary_aliases.jsonl"),
        "entity_relation_sample_set": _jsonl_field_names("entity_relation_samples.jsonl"),
    }
    for contract in object_semantic_contracts:
        if not _resolve_asset_path(contract.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract references a missing asset path",
                    context={"object_id": contract.object_id, "asset_path": contract.asset_path},
                )
            )
        contract_fields = set(contract.field_names)
        if not contract.record_kind:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_RECORD_KIND_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract is missing its record kind",
                    context={"object_id": contract.object_id},
                )
            )
        if contract.primary_key not in contract_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_PRIMARY_KEY_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract primary key is not part of the frozen field set",
                    context={"object_id": contract.object_id, "primary_key": contract.primary_key},
                )
            )
        missing_integration_fields = tuple(sorted(set(contract.integration_fields) - contract_fields))
        if missing_integration_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_INTEGRATION_FIELD_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract integration fields are not fully covered by the frozen field set",
                    context={"object_id": contract.object_id, "missing_fields": missing_integration_fields},
                )
            )
        missing_trace_fields = tuple(sorted(set(contract.trace_fields) - contract_fields))
        if missing_trace_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_TRACE_FIELD_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract trace fields are not fully covered by the frozen field set",
                    context={"object_id": contract.object_id, "missing_fields": missing_trace_fields},
                )
            )
        expected_fields = expected_object_fields.get(contract.object_id)
        if expected_fields is not None and contract.field_names != expected_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_OBJECT_SEMANTIC_CLASS_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="object semantic contract field order does not match the typed surface",
                    context={"object_id": contract.object_id, "expected": expected_fields, "observed": contract.field_names},
                )
            )
        observed_fields = observed_asset_fields.get(contract.object_id)
        if observed_fields:
            missing_asset_fields = tuple(sorted(set(contract.field_names) - set(observed_fields)))
            unexpected_asset_fields = tuple(sorted(set(observed_fields) - set(contract.field_names)))
            if missing_asset_fields or unexpected_asset_fields:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_OBJECT_SEMANTIC_ASSET_FIELD_DRIFT",
                        severity=DiagnosticSeverity.WARNING,
                        message="object semantic contract field set does not match the frozen asset rows",
                        context={
                            "object_id": contract.object_id,
                            "missing_fields": missing_asset_fields,
                            "unexpected_fields": unexpected_asset_fields,
                        },
                    )
                )
    if not workflow_services:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_WORKFLOW_SERVICES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing workflow service surface records",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not shared_foundation_entries:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_SHARED_FOUNDATION_ENTRIES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing shared foundation alignment summary entries",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not acceptance_threshold_entries:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_ACCEPTANCE_THRESHOLDS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing acceptance threshold entries",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not external_bridge_policy_entries:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_BRIDGE_POLICY_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing explicit bridge policy entries",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not hardware_evaluation_lanes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_HARDWARE_LANES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing hardware evaluation lanes",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not packet_acceptance_case_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_PACKET_CASE_BOUNDARY_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing the frozen public acceptance case boundary",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not packet_acceptance_gate_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_PACKET_GATE_BOUNDARY_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing the frozen public acceptance gate boundary",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )
    if not packet_lexical_trace_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_PACKET_LEXICAL_TRACE_BOUNDARY_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation packet is missing the frozen lexical trace boundary",
                context={"packet": str(asset.get("packet", TEXT_FOUNDATION_PACKET))},
            )
        )

    dependency_target_sets = {
        "workflow": workflow_ids,
        "shared_layer": shared_layer_ids,
        "reference_profile": set(reference_profiles),
    }
    for relation in dependency_alignments:
        known_targets = dependency_target_sets.get(relation.target_type)
        if known_targets is None or relation.target_id not in known_targets:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_DEPENDENCY_TARGET_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="dependency alignment references an unknown target",
                    context={
                        "relation_id": relation.relation_id,
                        "target_type": relation.target_type,
                        "target_id": relation.target_id,
                    },
                )
            )
        for evidence_asset in relation.evidence_assets:
            if not _resolve_asset_path(evidence_asset).exists():
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_DEPENDENCY_EVIDENCE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="dependency alignment references a missing evidence asset",
                        context={"relation_id": relation.relation_id, "asset_path": evidence_asset},
                    )
                )

    documented_coverage = set()
    for document in documentation_assets:
        if not _resolve_asset_path(document.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_DOCUMENTATION_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="documentation asset references a missing path",
                    context={"document_id": document.document_id, "asset_path": document.asset_path},
                )
            )
        documented_coverage.update(document.coverage_tags)
    required_document_coverage = {
        "functionality",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
    }
    missing_coverage = tuple(sorted(required_document_coverage - documented_coverage))
    if missing_coverage:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_DOCUMENTATION_COVERAGE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation documentation assets do not cover every freeze-stage delivery surface",
                context={"missing_coverage": missing_coverage},
            )
        )

    required_checklist_areas = {
        "object_semantics",
        "shared_foundation",
        "acceptance_samples",
        "promotion_boundaries",
    }
    checklist_deliverables = _stage_checklist_deliverable_inventory(
        frozen_object_ids=frozen_object_ids,
        object_semantic_contracts=object_semantic_contracts,
        runtime_bindings=runtime_bindings,
        capability_commitments=capability_commitments,
        dependency_alignments=dependency_alignments,
        acceptance_cases=full_acceptance_cases,
        acceptance_gates=full_acceptance_gates,
        lexical_trace_samples=all_lexical_trace_samples,
        promotion_milestones=promotion_milestones,
        external_bridge_plans=external_bridge_plans,
        formal_asset_return_paths=formal_asset_return_paths,
    )
    checklist_areas = {item.area for item in stage_checklist}
    missing_checklist_areas = tuple(sorted(required_checklist_areas - checklist_areas))
    if missing_checklist_areas:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_STAGE_CHECKLIST_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="text foundation stage checklist does not cover every required freeze-stage control area",
                context={"missing_areas": missing_checklist_areas},
            )
        )
    for checklist_item in stage_checklist:
        if not checklist_item.deliverables:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_STAGE_CHECKLIST_DELIVERABLES_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="stage checklist is missing its frozen deliverable inventory",
                    context={"checklist_id": checklist_item.checklist_id},
                )
            )
        unknown_deliverables = tuple(
            deliverable
            for deliverable in checklist_item.deliverables
            if deliverable not in checklist_deliverables
        )
        if unknown_deliverables:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="stage checklist references an unknown frozen deliverable surface",
                    context={
                        "checklist_id": checklist_item.checklist_id,
                        "deliverables": unknown_deliverables,
                    },
                )
            )
        missing_deliverables = tuple(
            deliverable
            for deliverable in checklist_item.deliverables
            if deliverable in checklist_deliverables and not checklist_deliverables[deliverable]
        )
        if missing_deliverables:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_GAP",
                    severity=DiagnosticSeverity.WARNING,
                    message="stage checklist deliverables are not fully materialized in the frozen packet inventory",
                    context={
                        "checklist_id": checklist_item.checklist_id,
                        "missing_deliverables": missing_deliverables,
                    },
                )
            )
        for workflow_id in checklist_item.owner_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_STAGE_CHECKLIST_WORKFLOW_UNKNOWN",
                        severity=DiagnosticSeverity.WARNING,
                        message="stage checklist references an unknown workflow",
                        context={"checklist_id": checklist_item.checklist_id, "workflow_id": workflow_id},
                    )
                )
        for evidence_asset in checklist_item.evidence_assets:
            if not _resolve_asset_path(evidence_asset).exists():
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_STAGE_CHECKLIST_EVIDENCE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="stage checklist references a missing evidence asset",
                        context={"checklist_id": checklist_item.checklist_id, "asset_path": evidence_asset},
                    )
                )
    for service in workflow_services:
        if service.workflow_id not in workflow_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKFLOW_SERVICE_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="workflow service surface references an unknown workflow",
                    context={"workflow_id": service.workflow_id},
                )
            )
        for entrypoint in service.entrypoints:
            if entrypoint not in public_capability_ids and entrypoint not in frozen_object_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKFLOW_SERVICE_ENTRYPOINT_UNKNOWN",
                        severity=DiagnosticSeverity.WARNING,
                        message="workflow service surface references an unknown entrypoint",
                        context={"workflow_id": service.workflow_id, "entrypoint": entrypoint},
                    )
                )
    return TextFoundationPacket(
        packet=str(asset.get("packet", TEXT_FOUNDATION_PACKET)),
        stage=str(asset.get("stage", TEXT_FOUNDATION_STAGE)),
        version_semantics=str(asset.get("version_semantics", TEXT_FOUNDATION_VERSION)),
        frozen_objects=tuple(str(name) for name in asset.get("frozen_objects", ())),
        public_capabilities=tuple(str(name) for name in asset.get("public_capabilities", ())),
        internal_validation_only_capabilities=tuple(
            str(name) for name in asset.get("internal_validation_only_capabilities", ())
        ),
        workflows_served=tuple(dict(item) for item in asset.get("workflows_served", ())),
        shared_foundation_alignment=dict(asset.get("shared_foundation_alignment", {})),
        acceptance_thresholds=dict(asset.get("acceptance_thresholds", {})),
        acceptance_cases=packet_acceptance_cases,
        asset_paths=tuple(str(name) for name in asset.get("asset_paths", ())),
        integration_targets=tuple(str(name) for name in asset.get("integration_targets", ())),
        hardware_evaluation_lanes=hardware_evaluation_lanes,
        external_bridge_policy=dict(asset.get("external_bridge_policy", {})),
        surface_packet=surface_packet,
        packet_acceptance_case_ids=packet_acceptance_case_ids,
        supplemental_acceptance_case_ids=supplemental_case_ids,
        supplemental_acceptance_cases=supplemental_acceptance_cases,
        packet_acceptance_gate_ids=packet_acceptance_gate_ids,
        supplemental_acceptance_gate_ids=supplemental_gate_ids,
        supplemental_acceptance_gates=supplemental_acceptance_gates,
        packet_lexical_trace_ids=packet_lexical_trace_ids,
        supplemental_lexical_trace_ids=supplemental_trace_ids,
        supplemental_lexical_trace_samples=supplemental_lexical_trace_samples,
        workflow_services=workflow_services,
        shared_foundation_entries=shared_foundation_entries,
        acceptance_threshold_entries=acceptance_threshold_entries,
        external_bridge_policy_entries=external_bridge_policy_entries,
        formal_objects=formal_objects,
        object_semantic_contracts=object_semantic_contracts,
        workflows=workflows,
        acceptance_gates=packet_acceptance_gates,
        template_assets=text_template_assets(),
        runtime_bindings=runtime_bindings,
        capability_commitments=capability_commitments,
        promotion_milestones=promotion_milestones,
        external_bridge_plans=external_bridge_plans,
        formal_asset_return_paths=formal_asset_return_paths,
        dependency_alignments=dependency_alignments,
        documentation_assets=documentation_assets,
        stage_checklist=stage_checklist,
        lexical_trace_samples=lexical_trace_samples,
        all_lexical_trace_samples=all_lexical_trace_samples,
        reference_profiles=reference_profiles,
        missing_asset_paths=tuple(missing_assets),
        fallback_mismatch_ids=tuple(fallback_mismatch_ids),
        diagnostics=tuple(diagnostics),
    )


def text_foundation_workspace_entry() -> TextFoundationWorkspaceEntry:
    packet = text_foundation_packet()
    catalog = text_corpus_catalog()
    tasks = literature_parsing_task_sheet()
    terms = term_alias_glossary()
    relations = entity_relation_sample_set()
    capability_commitments = text_capability_commitments()
    promotion_milestones = text_promotion_milestones()
    bridge_plans = text_external_bridge_plans()
    lexical_trace_samples = packet.lexical_trace_samples
    supplemental_lexical_trace_samples = packet.supplemental_lexical_trace_samples
    lexical_traces = lexical_trace_samples + supplemental_lexical_trace_samples
    evaluation = _workspace_acceptance_evaluation()
    full_case_reports = text_evaluate_acceptance(public_only=False).case_reports
    packet_acceptance_case_reports, _ = _select_named_subset(
        full_case_reports,
        packet.packet_acceptance_case_ids,
        lambda report: report.case_id,
    )
    supplemental_acceptance_case_reports, _ = _select_named_subset(
        full_case_reports,
        packet.supplemental_acceptance_case_ids,
        lambda report: report.case_id,
    )
    packet_acceptance_gate_reports, _ = _select_named_subset(
        evaluation.gate_reports,
        packet.packet_acceptance_gate_ids,
        lambda report: report.gate_id,
    )
    supplemental_acceptance_gate_reports, _ = _select_named_subset(
        evaluation.gate_reports,
        packet.supplemental_acceptance_gate_ids,
        lambda report: report.gate_id,
    )
    diagnostics = list(packet.diagnostics)
    diagnostics.extend(evaluation.diagnostics)
    diagnostics.extend(
        _workspace_boundary_diagnostics(
            capability_commitments,
            promotion_milestones,
            bridge_plans,
        )
    )

    catalog_by_id = {entry.corpus_id: entry for entry in catalog}
    case_by_id = {case.case_id: case for case in text_acceptance_suite()}
    term_ids = {record.term_id for record in terms}
    workflow_ids = {workflow.workflow_id for workflow in text_workflow_contracts()}
    formal_objects_by_id = {item.object_id: item for item in text_formal_objects()}
    frozen_objects = set(formal_objects_by_id)
    gate_ids = {gate.gate_id for gate in text_acceptance_gates(public_only=False)}
    runtime_binding_ids = {binding.binding_id for binding in text_runtime_bindings()}
    shared_layer_ids = {binding.shared_layer for binding in text_runtime_bindings()}
    capability_ids = {commitment.capability_id for commitment in capability_commitments}
    template_assets_by_id = {
        template.template_id: template for template in text_template_assets()
    }
    template_asset_ids = set(template_assets_by_id)
    bridge_plans_by_id = {bridge_plan.bridge_id: bridge_plan for bridge_plan in bridge_plans}
    semantic_contracts = {item.object_id: item for item in text_object_semantic_contracts()}
    required_catalog_views = {"catalog_view", "workspace_compare", "workspace_archive"}
    catalog_record_kind = semantic_contracts["text_corpus_catalog"].record_kind
    task_record_kind = semantic_contracts["literature_parsing_task_sheet"].record_kind
    term_record_kind = semantic_contracts["term_alias_glossary"].record_kind
    relation_record_kind = semantic_contracts["entity_relation_sample_set"].record_kind
    frozen_catalog_by_id = {
        item.corpus_id: item for item in _text_corpus_catalog_asset_entries()
    }
    frozen_task_by_id = {
        item.task_id: item for item in _literature_parsing_task_asset_entries()
    }

    for entry in catalog:
        frozen_catalog_entry = frozen_catalog_by_id.get(entry.corpus_id)
        if entry.workspace_object_kind != catalog_record_kind:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_KIND_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry does not expose the frozen workspace object kind",
                    context={"corpus_id": entry.corpus_id, "workspace_object_kind": entry.workspace_object_kind},
                )
            )
        asset_path = _resolve_asset_path(entry.asset_path)
        if not asset_path.exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry points to a missing asset",
                    context={"corpus_id": entry.corpus_id, "asset_path": entry.asset_path},
                )
            )
            continue
        report = read_text_intake_report(asset_path, document_id=entry.corpus_id)
        if entry.workflow_id and entry.workflow_id not in workflow_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_PRIMARY_WORKFLOW_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry references an unknown primary workflow",
                    context={"corpus_id": entry.corpus_id, "workflow_id": entry.workflow_id},
                )
            )
        if entry.acceptance_case_id and entry.acceptance_case_id not in case_by_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_PRIMARY_CASE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry references an unknown primary acceptance case",
                    context={"corpus_id": entry.corpus_id, "case_id": entry.acceptance_case_id},
                )
            )
        if entry.encoding is not TextEncodingKind.UNKNOWN and not _encoding_matches(entry.encoding, report.source_encoding):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_ENCODING_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog encoding does not match the observed intake encoding",
                    context={
                        "corpus_id": entry.corpus_id,
                        "expected_encoding": entry.encoding.value,
                        "observed_encoding": report.source_encoding.value,
                    },
                )
            )
        expected_fields = set(entry.metadata_fields)
        observed_fields = set(report.metadata_fields)
        if entry.format_kind is not TextFormatKind.UNKNOWN and not _format_matches(entry.format_kind, report.format_kind):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_FORMAT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog format does not match the observed intake format",
                    context={
                        "corpus_id": entry.corpus_id,
                        "expected_format": entry.format_kind.value,
                        "observed_format": report.format_kind.value,
                    },
                )
            )
        missing_fields = tuple(sorted(expected_fields - observed_fields))
        if missing_fields:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_METADATA_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog metadata fields are not fully materialized in the intake report",
                    context={"corpus_id": entry.corpus_id, "missing_fields": missing_fields},
                )
            )
        if (
            entry.metadata_fields
            and report.metadata_fields
            and tuple(entry.metadata_fields) != tuple(report.metadata_fields)
            and expected_fields == observed_fields
            and not missing_fields
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_METADATA_ORDER_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog metadata field order does not match the observed intake report order",
                    context={
                        "corpus_id": entry.corpus_id,
                        "expected_fields": tuple(entry.metadata_fields),
                        "observed_fields": tuple(report.metadata_fields),
                    },
                )
            )
        if entry.status == "public":
            unexpected_fields = tuple(sorted(observed_fields - expected_fields))
            if unexpected_fields:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CATALOG_METADATA_DRIFT",
                        severity=DiagnosticSeverity.WARNING,
                        message="public corpus intake report exposes metadata fields not frozen in the catalog asset",
                        context={"corpus_id": entry.corpus_id, "unexpected_fields": unexpected_fields},
                    )
                )
        for case_id in entry.acceptance_case_ids:
            if case_id not in case_by_id:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CATALOG_CASE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="corpus catalog entry references a missing acceptance case",
                        context={"corpus_id": entry.corpus_id, "case_id": case_id},
                    )
                )
        if entry.acceptance_case_id and entry.acceptance_case_id not in entry.acceptance_case_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_CASESET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog primary acceptance case is not included in its declared acceptance case set",
                    context={"corpus_id": entry.corpus_id, "case_id": entry.acceptance_case_id},
                )
            )
        for workflow_id in entry.workflow_lanes:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CATALOG_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="corpus catalog entry references an unknown workflow",
                        context={"corpus_id": entry.corpus_id, "workflow_id": workflow_id},
                    )
                )
        if (
            frozen_catalog_entry is not None
            and entry.workflow_id != frozen_catalog_entry.workflow_id
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_LANE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog primary workflow drifted from the frozen asset contract",
                    context={
                        "corpus_id": entry.corpus_id,
                        "expected_workflow_id": frozen_catalog_entry.workflow_id,
                        "observed_workflow_id": entry.workflow_id,
                    },
                )
            )
        elif entry.workflow_id and entry.workflow_id not in entry.workflow_lanes:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_LANE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog primary workflow is not included in its declared workflow lanes",
                    context={"corpus_id": entry.corpus_id, "workflow_id": entry.workflow_id},
                )
            )
        missing_views = tuple(sorted(required_catalog_views - set(entry.workspace_views)))
        if missing_views:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_VIEWSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry is missing required workspace view semantics",
                    context={"corpus_id": entry.corpus_id, "missing_views": missing_views},
                )
            )
        if not entry.reuse_targets:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_REUSE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry is missing formal reuse targets for downstream workflows",
                    context={"corpus_id": entry.corpus_id},
                )
            )
        for target in entry.reuse_targets:
            if target not in frozen_objects:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CATALOG_REUSE_TARGET_UNKNOWN",
                        severity=DiagnosticSeverity.WARNING,
                        message="corpus catalog entry reuse target is not frozen as a formal object",
                        context={"corpus_id": entry.corpus_id, "target": target},
                    )
                )
        if not entry.comparison_group:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_COMPARE_GROUP_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry is missing a comparison group for workspace diff and reuse flows",
                    context={"corpus_id": entry.corpus_id},
                )
            )
        if not entry.archive_policy:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_ARCHIVE_POLICY_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry is missing an archive policy for project-space retention",
                    context={"corpus_id": entry.corpus_id},
                )
            )
        if entry.version_trace_count != len(entry.version_trace):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_VERSION_TRACE_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry version trace count does not match the version trace table",
                    context={"corpus_id": entry.corpus_id, "version_trace_count": entry.version_trace_count, "actual": len(entry.version_trace)},
                )
            )
        if entry.diagnostic_trace_count != len(entry.diagnostics):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_DIAGNOSTIC_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="corpus catalog entry diagnostic trace count does not match the diagnostic table",
                    context={"corpus_id": entry.corpus_id, "diagnostic_trace_count": entry.diagnostic_trace_count, "actual": len(entry.diagnostics)},
                )
            )
        if entry.status == "public" and "task_scheduler" not in entry.integration_targets:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_CATALOG_SCHEDULER_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="public corpus catalog entry should integrate with the unified task scheduler",
                    context={"corpus_id": entry.corpus_id},
                )
            )

    for task in tasks:
        frozen_task = frozen_task_by_id.get(task.task_id)
        if task.workspace_object_kind != task_record_kind:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_KIND_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet is missing the frozen workspace object kind marker",
                    context={"task_id": task.task_id, "workspace_object_kind": task.workspace_object_kind},
                )
            )
        if task.workflow_id and task.workflow_id not in workflow_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_WORKFLOW_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet references an unknown primary workflow",
                    context={"task_id": task.task_id, "workflow_id": task.workflow_id},
                )
            )
        if task.input_object and task.input_object not in frozen_objects:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_INPUT_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet input object is not frozen as a formal object",
                    context={"task_id": task.task_id, "input_object": task.input_object},
                )
            )
        if task.output_object and task.output_object not in frozen_objects:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_PRIMARY_OUTPUT_UNKNOWN",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet primary output object is not frozen as a formal object",
                    context={"task_id": task.task_id, "output_object": task.output_object},
                )
            )
        if task.acceptance_case_id and task.acceptance_case_id not in case_by_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_PRIMARY_CASE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet references an unknown primary acceptance case",
                    context={"task_id": task.task_id, "case_id": task.acceptance_case_id},
                )
            )
        if not _resolve_asset_path(task.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet references a missing backing asset",
                    context={"task_id": task.task_id, "asset_path": task.asset_path},
                )
            )
        for corpus_id in task.input_corpus_ids:
            if corpus_id not in catalog_by_id:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_CORPUS_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet references a missing corpus catalog entry",
                        context={"task_id": task.task_id, "corpus_id": corpus_id},
                    )
                )
        for case_id in task.acceptance_case_ids:
            if case_id not in case_by_id:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_CASE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet references a missing acceptance case",
                        context={"task_id": task.task_id, "case_id": case_id},
                    )
                )
        if task.scheduler_lane != "task_scheduler":
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_SCHEDULER_LANE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet should stay on the unified task scheduler lane during foundation freeze",
                    context={"task_id": task.task_id, "scheduler_lane": task.scheduler_lane},
                )
            )
        if not task.downstream_workflows:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_DOWNSTREAM_WORKFLOWS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet is missing downstream workflow routing metadata",
                    context={"task_id": task.task_id},
                )
            )
        if not task.template_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_TEMPLATES_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet is missing template asset references required for reproducible workflow handoff",
                    context={"task_id": task.task_id},
                )
            )
        for workflow_id in task.downstream_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_DOWNSTREAM_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet references an unknown downstream workflow",
                        context={"task_id": task.task_id, "workflow_id": workflow_id},
                    )
                )
        for template_id in task.template_ids:
            if template_id not in template_asset_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_TEMPLATE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet references an unknown template asset",
                        context={"task_id": task.task_id, "template_id": template_id},
                    )
                )
                continue
            template = template_assets_by_id[template_id]
            if template.scenario != task.scenario:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_TEMPLATE_SCENARIO_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet template asset scenario does not match the task scenario",
                        context={
                            "task_id": task.task_id,
                            "template_id": template_id,
                            "task_scenario": task.scenario,
                            "template_scenario": template.scenario,
                        },
                    )
                )
            if template.workflow_id not in task.workflow_lanes:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_TEMPLATE_WORKFLOW_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet template asset is not routed through one of the task workflow lanes",
                        context={
                            "task_id": task.task_id,
                            "template_id": template_id,
                            "template_workflow_id": template.workflow_id,
                            "workflow_lanes": task.workflow_lanes,
                        },
                    )
                )
        expected_bridge_ids = {
            bridge_plan.bridge_id
            for corpus_id in task.input_corpus_ids
            if corpus_id in catalog_by_id
            for bridge_plan in bridge_plans
            if _bridge_matches_catalog_entry(bridge_plan, catalog_by_id[corpus_id])
        }
        missing_bridge_ids = tuple(sorted(expected_bridge_ids - set(task.required_bridge_ids)))
        if missing_bridge_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_BRIDGE_DECLARATION_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet consumes bridge-only corpus inputs without declaring the required bridge plan",
                    context={"task_id": task.task_id, "missing_bridge_ids": missing_bridge_ids},
                )
            )
        for bridge_id in task.required_bridge_ids:
            bridge_plan = bridge_plans_by_id.get(bridge_id)
            if bridge_plan is None:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_BRIDGE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet references an unknown external bridge plan",
                        context={"task_id": task.task_id, "bridge_id": bridge_id},
                    )
                )
                continue
            if task.workflow_id not in bridge_plan.workflow_lanes:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_BRIDGE_WORKFLOW_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet bridge declaration is not routed through the task primary workflow",
                        context={
                            "task_id": task.task_id,
                            "bridge_id": bridge_id,
                            "workflow_id": task.workflow_id,
                            "bridge_workflow_lanes": bridge_plan.workflow_lanes,
                        },
                    )
                )
            if not any(
                corpus_id in catalog_by_id
                and _bridge_matches_catalog_entry(bridge_plan, catalog_by_id[corpus_id])
                for corpus_id in task.input_corpus_ids
            ):
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_BRIDGE_SOURCE_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet bridge declaration does not match any declared input corpus family",
                        context={
                            "task_id": task.task_id,
                            "bridge_id": bridge_id,
                            "source_family": bridge_plan.source_family,
                        },
                    )
                )
        if frozen_task is not None and task.workflow_id != frozen_task.workflow_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_LANE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet primary workflow drifted from the frozen asset contract",
                    context={
                        "task_id": task.task_id,
                        "expected_workflow_id": frozen_task.workflow_id,
                        "observed_workflow_id": task.workflow_id,
                    },
                )
            )
        elif task.workflow_id and task.workflow_id not in task.workflow_lanes:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_LANE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet primary workflow is not included in its declared workflow lanes",
                    context={"task_id": task.task_id, "workflow_id": task.workflow_id},
                )
            )
        if task.acceptance_case_id and task.acceptance_case_id not in task.acceptance_case_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_CASESET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet primary acceptance case is not included in its declared acceptance case set",
                    context={"task_id": task.task_id, "case_id": task.acceptance_case_id},
                )
            )
        for output in task.required_outputs:
            if output not in frozen_objects:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TASK_OUTPUT_UNKNOWN",
                        severity=DiagnosticSeverity.WARNING,
                        message="task sheet requires an output not frozen as a formal object",
                        context={"task_id": task.task_id, "output": output},
                    )
                )
        if task.version_trace_count != len(task.version_trace):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_VERSION_TRACE_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet version trace count does not match the version trace table",
                    context={"task_id": task.task_id, "version_trace_count": task.version_trace_count, "actual": len(task.version_trace)},
                )
            )
        if task.diagnostic_trace_count != len(task.diagnostics):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TASK_DIAGNOSTIC_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="task sheet diagnostic trace count does not match the diagnostic table",
                    context={"task_id": task.task_id, "diagnostic_trace_count": task.diagnostic_trace_count, "actual": len(task.diagnostics)},
                )
            )

    for record in terms:
        if record.workspace_object_kind != term_record_kind:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_METADATA_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record is missing the formal workspace object kind marker",
                    context={"term_id": record.term_id},
                )
            )
        if not _resolve_asset_path(record.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record references a missing backing asset",
                    context={"term_id": record.term_id, "asset_path": record.asset_path},
                )
            )
        if not _required_value_present(record.revision):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_REVISION_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record is missing revision metadata",
                    context={"term_id": record.term_id},
                )
            )
        alias_names = {str(alias.get("alias", "")) for alias in record.aliases}
        if record.primary_alias and record.primary_alias not in alias_names:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_PRIMARY_ALIAS_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record primary alias is not materialized in the alias list",
                    context={"term_id": record.term_id, "primary_alias": record.primary_alias},
                )
            )
        if record.alias_count != len(record.aliases):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_ALIAS_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record alias_count does not match the alias table",
                    context={"term_id": record.term_id, "alias_count": record.alias_count, "actual": len(record.aliases)},
                )
            )
        if record.version_trace_count != len(record.version_trace):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_VERSION_TRACE_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record version trace count does not match the version trace table",
                    context={"term_id": record.term_id, "version_trace_count": record.version_trace_count, "actual": len(record.version_trace)},
                )
            )
        if record.diagnostic_trace_count != len(record.diagnostics):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_DIAGNOSTIC_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record diagnostic trace count does not match the diagnostic table",
                    context={"term_id": record.term_id, "diagnostic_trace_count": record.diagnostic_trace_count, "actual": len(record.diagnostics)},
                )
            )
        if not record.owner_workflows:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_OWNER_WORKFLOWS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record is missing owner workflow metadata required for cross-module tracing",
                    context={"term_id": record.term_id},
                )
            )
        for workflow_id in record.owner_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_TERM_OWNER_WORKFLOW_UNKNOWN",
                        severity=DiagnosticSeverity.WARNING,
                        message="term alias record references an unknown owner workflow",
                        context={"term_id": record.term_id, "workflow_id": workflow_id},
                    )
                )
        if not record.lineage_tags:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_LINEAGE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record is missing lineage tags required for module-to-module traceability",
                    context={"term_id": record.term_id},
                )
            )
        if not record.diagnostic_labels:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_TERM_DIAGNOSTIC_LABELS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="term alias record is missing diagnostic labels required for audit replay",
                    context={"term_id": record.term_id},
                )
            )

    for sample in relations:
        if sample.source_corpus_id not in catalog_by_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_CORPUS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample references a missing source corpus",
                    context={"sample_id": sample.sample_id, "source_corpus_id": sample.source_corpus_id},
                )
            )
        if sample.workspace_object_kind != relation_record_kind:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_OBJECT_KIND_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample is missing the formal workspace object kind marker",
                    context={"sample_id": sample.sample_id, "workspace_object_kind": sample.workspace_object_kind},
                )
            )
        if not _resolve_asset_path(sample.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample references a missing backing asset",
                    context={"sample_id": sample.sample_id, "asset_path": sample.asset_path},
                )
            )
        entity_ids = {str(entity.get("entity_id")) for entity in sample.entities}
        relation_ids = {str(relation.get("relation_id")) for relation in sample.relations}
        if sample.head_term_id and sample.head_term_id not in term_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_HEAD_TERM_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample references a missing head term",
                    context={"sample_id": sample.sample_id, "term_id": sample.head_term_id},
                )
            )
        if sample.tail_term_id and sample.tail_term_id not in term_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_TAIL_TERM_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample references a missing tail term",
                    context={"sample_id": sample.sample_id, "term_id": sample.tail_term_id},
                )
            )
        if not sample.consumer_workflows:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_CONSUMER_WORKFLOWS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample is missing consumer workflow routing metadata",
                    context={"sample_id": sample.sample_id},
                )
            )
        for workflow_id in sample.consumer_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_RELATION_CONSUMER_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="entity relation sample references an unknown consumer workflow",
                        context={"sample_id": sample.sample_id, "workflow_id": workflow_id},
                    )
                )
        for entity in sample.entities:
            canonical_term_id = str(entity.get("canonical_term_id", ""))
            if canonical_term_id and canonical_term_id not in term_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_RELATION_TERM_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="entity relation sample references a missing canonical term",
                        context={"sample_id": sample.sample_id, "term_id": canonical_term_id},
                    )
                )
        for relation in sample.relations:
            for endpoint_key in ("head", "tail"):
                endpoint = str(relation.get(endpoint_key, ""))
                if endpoint and endpoint not in entity_ids:
                    diagnostics.append(
                        DiagnosticRecord(
                            code="HALA_TEXT_WORKSPACE_RELATION_ENTITY_MISSING",
                            severity=DiagnosticSeverity.WARNING,
                            message="entity relation sample references a missing entity endpoint",
                            context={
                                "sample_id": sample.sample_id,
                                "relation_id": str(relation.get("relation_id", "")),
                                "endpoint": endpoint,
                            },
                        )
                    )
        if tuple(sorted(sample.entity_ids)) != tuple(sorted(entity_ids)):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_ENTITY_ID_SET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample entity_ids do not match the entity table",
                    context={"sample_id": sample.sample_id},
                )
            )
        if tuple(sorted(sample.relation_ids)) != tuple(sorted(relation_ids)):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_RELATION_ID_SET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample relation_ids do not match the relation table",
                    context={"sample_id": sample.sample_id},
                )
            )
        if sample.entity_count != len(sample.entities):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_ENTITY_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample entity_count does not match the entity table",
                    context={"sample_id": sample.sample_id, "entity_count": sample.entity_count, "actual": len(sample.entities)},
                )
            )
        if sample.relation_count != len(sample.relations):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_RELATION_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample relation_count does not match the relation table",
                    context={"sample_id": sample.sample_id, "relation_count": sample.relation_count, "actual": len(sample.relations)},
                )
            )
        if sample.version_trace_count != len(sample.version_trace):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_VERSION_TRACE_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample version trace count does not match the version trace table",
                    context={"sample_id": sample.sample_id, "version_trace_count": sample.version_trace_count, "actual": len(sample.version_trace)},
                )
            )
        if sample.diagnostic_trace_count != len(sample.diagnostics):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RELATION_DIAGNOSTIC_COUNT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="entity relation sample diagnostic trace count does not match the diagnostic table",
                    context={"sample_id": sample.sample_id, "diagnostic_trace_count": sample.diagnostic_trace_count, "actual": len(sample.diagnostics)},
                )
            )

    for trace in lexical_traces:
        if trace.document_id not in catalog_by_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_LEXICAL_CORPUS_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="rule lexical trace references a missing corpus catalog entry",
                    context={"trace_id": trace.trace_id, "document_id": trace.document_id},
                )
            )
        if not trace.rules_seen:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_LEXICAL_RULES_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="rule lexical trace is missing rule identifiers required for promotion review",
                    context={"trace_id": trace.trace_id},
                )
            )
        if trace.token_count <= 0:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_LEXICAL_EMPTY",
                    severity=DiagnosticSeverity.WARNING,
                    message="rule lexical trace is empty and cannot support benchmark comparison",
                    context={"trace_id": trace.trace_id},
                )
            )

    for commitment in capability_commitments:
        for workflow_id in commitment.workflow_lanes:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CAPABILITY_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="capability commitment references an unknown workflow",
                        context={"capability_id": commitment.capability_id, "workflow_id": workflow_id},
                    )
                )
        for object_id in commitment.formal_objects:
            if object_id not in frozen_objects:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CAPABILITY_OBJECT_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="capability commitment references an unknown formal object",
                        context={"capability_id": commitment.capability_id, "object_id": object_id},
                    )
                )
        for gate_id in commitment.acceptance_gate_ids:
            if gate_id not in gate_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CAPABILITY_GATE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="capability commitment references an unknown acceptance gate",
                        context={"capability_id": commitment.capability_id, "gate_id": gate_id},
                    )
                )
        for diagnostic_tag in commitment.diagnostic_tags:
            if diagnostic_tag not in runtime_binding_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_CAPABILITY_DIAGNOSTIC_TAG_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="capability commitment references an unknown runtime binding",
                        context={"capability_id": commitment.capability_id, "diagnostic_tag": diagnostic_tag},
                    )
                )

    for milestone in promotion_milestones:
        if milestone.capability_id not in capability_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_PROMOTION_CAPABILITY_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="promotion milestone references an unknown capability commitment",
                    context={"milestone_id": milestone.milestone_id, "capability_id": milestone.capability_id},
                )
            )
        for workflow_id in milestone.owner_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_PROMOTION_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="promotion milestone references an unknown owner workflow",
                        context={"milestone_id": milestone.milestone_id, "workflow_id": workflow_id},
                    )
                )
        for gate_id in milestone.required_gate_ids:
            if gate_id not in gate_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_PROMOTION_GATE_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="promotion milestone references an unknown acceptance gate",
                        context={"milestone_id": milestone.milestone_id, "gate_id": gate_id},
                    )
                )
        for asset_path in milestone.evidence_assets:
            if not _resolve_asset_path(asset_path).exists():
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_PROMOTION_ASSET_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="promotion milestone references a missing evidence asset",
                        context={"milestone_id": milestone.milestone_id, "asset_path": asset_path},
                    )
                )

    for bridge_plan in bridge_plans:
        for workflow_id in bridge_plan.workflow_lanes:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_BRIDGE_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="external bridge plan references an unknown workflow",
                        context={"bridge_id": bridge_plan.bridge_id, "workflow_id": workflow_id},
                    )
                )
        for object_id in bridge_plan.target_objects:
            if object_id not in frozen_objects:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_BRIDGE_OBJECT_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="external bridge plan references an unknown formal object",
                        context={"bridge_id": bridge_plan.bridge_id, "object_id": object_id},
                    )
                )

    expected_return_asset_ids = (
        "text_intake_report",
        "text_corpus_catalog",
        "literature_parsing_task_sheet",
        "term_alias_glossary",
        "entity_relation_sample_set",
    )
    observed_return_asset_ids = tuple(return_path.asset_id for return_path in packet.formal_asset_return_paths)
    if observed_return_asset_ids != expected_return_asset_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="formal asset return path inventory does not match the frozen workspace return surfaces",
                context={
                    "observed_asset_ids": observed_return_asset_ids,
                    "expected_asset_ids": expected_return_asset_ids,
                },
            )
        )

    for return_path in packet.formal_asset_return_paths:
        if return_path.asset_id not in frozen_objects:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RETURN_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="formal asset return path references an unknown frozen asset identifier",
                    context={"asset_id": return_path.asset_id},
                )
            )
        if return_path.return_target not in frozen_objects:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RETURN_TARGET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="formal asset return path references an unknown return target",
                    context={"asset_id": return_path.asset_id, "return_target": return_path.return_target},
                )
            )
        elif return_path.return_target != return_path.asset_id:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="formal asset return path return target does not match the owning frozen asset contract",
                    context={
                        "asset_id": return_path.asset_id,
                        "return_target": return_path.return_target,
                        "expected_return_target": return_path.asset_id,
                    },
                )
            )
        for workflow_id in return_path.source_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="formal asset return path references an unknown source workflow",
                        context={"asset_id": return_path.asset_id, "workflow_id": workflow_id},
                    )
                )
        if return_path.asset_id in formal_objects_by_id:
            expected_source_workflows = formal_objects_by_id[return_path.asset_id].required_by_workflows
            if set(return_path.source_workflows) != set(expected_source_workflows):
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_CONTRACT_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="formal asset return path source workflows do not match the owning formal object workflow contract",
                        context={
                            "asset_id": return_path.asset_id,
                            "source_workflows": return_path.source_workflows,
                            "expected_source_workflows": expected_source_workflows,
                        },
                    )
                )
        if return_path.required_stage != packet.stage:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_RETURN_STAGE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="formal asset return path declares a stage outside the frozen workspace entry stage",
                    context={
                        "asset_id": return_path.asset_id,
                        "required_stage": return_path.required_stage,
                        "expected_stage": packet.stage,
                    },
                )
            )

    for relation in packet.dependency_alignments:
        if relation.target_type == "workflow" and relation.target_id not in workflow_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_DEPENDENCY_WORKFLOW_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="dependency alignment references an unknown workflow",
                    context={"relation_id": relation.relation_id, "target_id": relation.target_id},
                )
            )
        if relation.target_type == "shared_layer" and relation.target_id not in shared_layer_ids:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_DEPENDENCY_SHARED_LAYER_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="dependency alignment references an unknown shared foundation layer",
                    context={"relation_id": relation.relation_id, "target_id": relation.target_id},
                )
            )
        if relation.target_type == "reference_profile" and relation.target_id not in packet.reference_profiles:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_DEPENDENCY_REFERENCE_PROFILE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="dependency alignment references an unknown reference profile",
                    context={"relation_id": relation.relation_id, "target_id": relation.target_id},
                )
            )

    for document in packet.documentation_assets:
        if not _resolve_asset_path(document.asset_path).exists():
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_TEXT_WORKSPACE_DOCUMENTATION_ASSET_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="documentation asset references a missing path",
                    context={"document_id": document.document_id, "asset_path": document.asset_path},
                )
            )

    for checklist_item in packet.stage_checklist:
        for workflow_id in checklist_item.owner_workflows:
            if workflow_id not in workflow_ids:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_TEXT_WORKSPACE_STAGE_CHECKLIST_WORKFLOW_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="stage checklist references an unknown workflow",
                        context={"checklist_id": checklist_item.checklist_id, "workflow_id": workflow_id},
                    )
                )

    if not any(item.severity is DiagnosticSeverity.WARNING for item in diagnostics):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_TEXT_WORKSPACE_AUDIT_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="text foundation workspace entry passed cross-asset audit",
                context={"object_count": len(packet.formal_objects)},
            )
        )

    audit_passed = all(item.severity is DiagnosticSeverity.INFO for item in diagnostics)
    return TextFoundationWorkspaceEntry(
        entry_id=TEXT_FOUNDATION_WORKSPACE_ENTRY_ID,
        foundation_packet=packet,
        corpus_catalog=catalog,
        literature_tasks=tasks,
        term_glossary=terms,
        relation_samples=relations,
        template_assets=packet.template_assets,
        runtime_bindings=packet.runtime_bindings,
        capability_commitments=packet.capability_commitments,
        promotion_milestones=packet.promotion_milestones,
        dependency_alignments=packet.dependency_alignments,
        documentation_assets=packet.documentation_assets,
        stage_checklist=packet.stage_checklist,
        formal_asset_return_paths=packet.formal_asset_return_paths,
        acceptance_evaluation=evaluation,
        integration_targets=packet.integration_targets,
        diagnostics=tuple(diagnostics),
        lexical_trace_samples=lexical_trace_samples,
        supplemental_lexical_trace_samples=supplemental_lexical_trace_samples,
        packet_acceptance_case_reports=packet_acceptance_case_reports,
        supplemental_acceptance_case_reports=supplemental_acceptance_case_reports,
        acceptance_case_reports=evaluation.case_reports,
        packet_acceptance_gate_reports=packet_acceptance_gate_reports,
        supplemental_acceptance_gate_reports=supplemental_acceptance_gate_reports,
        acceptance_gate_reports=evaluation.gate_reports,
        failing_gate_ids=evaluation.failing_gate_ids,
        schema_version=1,
        version_tag=TEXT_FOUNDATION_VERSION,
        workspace_object_kind=TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND,
        audit_passed=audit_passed,
        passed=audit_passed and evaluation.passed,
    )


def text_foundation_workspace_entry_catalog_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    corpus_id: str,
) -> Optional[TextCorpusCatalogEntry]:
    if entry is None:
        return None
    return entry.catalog_find(corpus_id)


def text_foundation_workspace_entry_task_sheet_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    task_id: str,
) -> Optional[LiteratureParsingTask]:
    if entry is None:
        return None
    return entry.task_sheet_find(task_id)


def text_foundation_workspace_entry_term_alias_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    term_id: str,
) -> Optional[TermAliasRecord]:
    if entry is None:
        return None
    return entry.term_alias_find(term_id)


def text_foundation_workspace_entry_relation_sample_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    sample_id: str,
) -> Optional[EntityRelationSample]:
    if entry is None:
        return None
    return entry.relation_sample_find(sample_id)


def text_foundation_workspace_entry_template_asset_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    template_id: str,
) -> Optional[TextTemplateAsset]:
    if entry is None:
        return None
    return entry.template_asset_find(template_id)


def text_foundation_workspace_entry_runtime_binding_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    binding_id: str,
) -> Optional[TextRuntimeBinding]:
    if entry is None:
        return None
    return entry.runtime_binding_find(binding_id)


def text_foundation_workspace_entry_capability_commitment_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    capability_id: str,
) -> Optional[TextCapabilityCommitment]:
    if entry is None:
        return None
    return entry.capability_commitment_find(capability_id)


def text_foundation_workspace_entry_promotion_milestone_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    milestone_id: str,
) -> Optional[TextPromotionMilestone]:
    if entry is None:
        return None
    return entry.promotion_milestone_find(milestone_id)


def text_foundation_workspace_entry_dependency_alignment_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    relation_id: str,
) -> Optional[TextDependencyAlignment]:
    if entry is None:
        return None
    return entry.dependency_alignment_find(relation_id)


def text_foundation_workspace_entry_documentation_asset_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    document_id: str,
) -> Optional[TextDocumentationAsset]:
    if entry is None:
        return None
    return entry.documentation_asset_find(document_id)


def text_foundation_workspace_entry_external_bridge_plan_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    bridge_id: str,
) -> Optional[TextExternalBridgePlan]:
    if entry is None:
        return None
    return entry.external_bridge_plan_find(bridge_id)


def text_foundation_workspace_entry_formal_asset_return_path_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    asset_id: str,
) -> Optional[TextFormalAssetReturnPath]:
    if entry is None:
        return None
    return entry.formal_asset_return_path_find(asset_id)


def text_foundation_workspace_entry_stage_checklist_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    checklist_id: str,
) -> Optional[TextStageChecklistItem]:
    if entry is None:
        return None
    return entry.stage_checklist_find(checklist_id)


def text_foundation_workspace_entry_lexical_trace_sample_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    trace_id: str,
) -> Optional[TextLexicalTrace]:
    if entry is None:
        return None
    return entry.lexical_trace_sample_find(trace_id)


def text_foundation_workspace_entry_acceptance_case_report_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    case_id: str,
) -> Optional[TextAcceptanceCaseReport]:
    if entry is None:
        return None
    return entry.acceptance_case_report_find(case_id)


def text_foundation_workspace_entry_acceptance_gate_report_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    gate_id: str,
) -> Optional[TextAcceptanceGateReport]:
    if entry is None:
        return None
    return entry.acceptance_gate_report_find(gate_id)


def hala_text_detect_encoding(raw: bytes) -> TextEncodingProbe:
    return detect_text_encoding(raw)


def hala_text_read_intake_report(path: str | Path, *, document_id: Optional[str] = None) -> TextIntakeReport:
    return read_text_intake_report(path, document_id=document_id)


def hala_text_scan_corpus_catalog(*, public_only: bool = True) -> Tuple[TextIntakeReport, ...]:
    return scan_text_corpus_catalog(public_only=public_only)


def hala_text_scan_corpus_entry(entry: TextCorpusCatalogEntry | str) -> TextIntakeReport:
    return scan_text_corpus_entry(entry)


def hala_text_corpus_catalog() -> Tuple[TextCorpusCatalogEntry, ...]:
    return text_corpus_catalog()


def hala_text_literature_parsing_task_sheet() -> Tuple[LiteratureParsingTask, ...]:
    return literature_parsing_task_sheet()


def hala_text_term_alias_glossary() -> Tuple[TermAliasRecord, ...]:
    return term_alias_glossary()


def hala_text_entity_relation_sample_set() -> Tuple[EntityRelationSample, ...]:
    return entity_relation_sample_set()


def hala_text_build_lexical_trace(
    text: str,
    *,
    document_id: str = "text_document",
) -> TextLexicalTrace:
    return build_text_lexical_trace(text, document_id=document_id)


def hala_text_read_lexical_trace(path: str | Path, *, document_id: Optional[str] = None) -> TextLexicalTrace:
    return read_text_lexical_trace(path, document_id=document_id)


def hala_text_build_subword_tokenization(
    text: str,
    *,
    document_id: str = "text_document",
) -> TextSubwordTokenization:
    return build_text_subword_tokenization(text, document_id=document_id)


def hala_text_read_subword_tokenization(
    path: str | Path,
    *,
    document_id: Optional[str] = None,
) -> TextSubwordTokenization:
    return read_text_subword_tokenization(path, document_id=document_id)


def hala_text_align_bm25_query(
    documents: Sequence[Any],
    query_text: str,
) -> TextBM25Alignment:
    return align_text_bm25_query(documents, query_text)


def hala_text_seed_entity_relations(
    text: str,
    *,
    document_id: str = "text_document",
) -> TextRelationSeeding:
    return seed_text_entity_relations(text, document_id=document_id)


def hala_text_read_relation_seeding(
    path: str | Path,
    *,
    document_id: Optional[str] = None,
) -> TextRelationSeeding:
    return read_text_relation_seeding(path, document_id=document_id)


def hala_text_rule_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    return text_rule_lexical_trace_samples()


def hala_text_acceptance_suite(*, public_only: bool = False) -> Tuple[TextAcceptanceCase, ...]:
    return text_acceptance_suite(public_only=public_only)


def hala_text_run_acceptance_case(case: TextAcceptanceCase | str) -> TextAcceptanceCaseReport:
    return run_text_acceptance_case(case)


def hala_text_formal_objects() -> Tuple[TextFormalObject, ...]:
    return text_formal_objects()


def hala_text_object_semantic_contracts() -> Tuple[TextObjectSemanticContract, ...]:
    return text_object_semantic_contracts()


def hala_text_workflow_contracts() -> Tuple[TextWorkflowContract, ...]:
    return text_workflow_contracts()


def hala_text_acceptance_gates(*, public_only: bool = True) -> Tuple[TextAcceptanceGate, ...]:
    return text_acceptance_gates(public_only=public_only)


def hala_text_template_assets() -> Tuple[TextTemplateAsset, ...]:
    return text_template_assets()


def hala_text_runtime_bindings() -> Tuple[TextRuntimeBinding, ...]:
    return text_runtime_bindings()


def hala_text_workflow_services() -> Tuple[TextWorkflowService, ...]:
    return text_workflow_services()


def hala_text_shared_foundation_entries() -> Tuple[TextFoundationAlignmentEntry, ...]:
    return text_shared_foundation_entries()


def hala_text_acceptance_threshold_entries() -> Tuple[TextAcceptanceThresholdEntry, ...]:
    return text_acceptance_threshold_entries()


def hala_text_external_bridge_policy_entries() -> Tuple[TextBridgePolicyEntry, ...]:
    return text_external_bridge_policy_entries()


def hala_text_foundation_packet_acceptance_case_ids() -> Tuple[str, ...]:
    return text_foundation_packet_acceptance_case_ids()


def hala_text_foundation_packet_acceptance_cases() -> Tuple[TextAcceptanceCase, ...]:
    return text_foundation_packet_acceptance_cases()


def hala_text_foundation_supplemental_acceptance_case_ids() -> Tuple[str, ...]:
    return text_foundation_supplemental_acceptance_case_ids()


def hala_text_foundation_supplemental_acceptance_cases() -> Tuple[TextAcceptanceCase, ...]:
    return text_foundation_supplemental_acceptance_cases()


def hala_text_foundation_packet_acceptance_gate_ids() -> Tuple[str, ...]:
    return text_foundation_packet_acceptance_gate_ids()


def hala_text_foundation_packet_acceptance_gates() -> Tuple[TextAcceptanceGate, ...]:
    return text_foundation_packet_acceptance_gates()


def hala_text_foundation_supplemental_acceptance_gate_ids() -> Tuple[str, ...]:
    return text_foundation_supplemental_acceptance_gate_ids()


def hala_text_foundation_supplemental_acceptance_gates() -> Tuple[TextAcceptanceGate, ...]:
    return text_foundation_supplemental_acceptance_gates()


def hala_text_foundation_packet_lexical_trace_ids() -> Tuple[str, ...]:
    return text_foundation_packet_lexical_trace_ids()


def hala_text_foundation_packet_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    return text_foundation_packet_lexical_trace_samples()


def hala_text_foundation_supplemental_lexical_trace_ids() -> Tuple[str, ...]:
    return text_foundation_supplemental_lexical_trace_ids()


def hala_text_foundation_supplemental_lexical_trace_samples() -> Tuple[TextLexicalTrace, ...]:
    return text_foundation_supplemental_lexical_trace_samples()


def hala_text_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return text_hardware_evaluation_lanes()


def hala_text_capability_commitments() -> Tuple[TextCapabilityCommitment, ...]:
    return text_capability_commitments()


def hala_text_promotion_milestones() -> Tuple[TextPromotionMilestone, ...]:
    return text_promotion_milestones()


def hala_text_external_bridge_plans() -> Tuple[TextExternalBridgePlan, ...]:
    return text_external_bridge_plans()


def hala_text_formal_asset_return_paths() -> Tuple[TextFormalAssetReturnPath, ...]:
    return text_formal_asset_return_paths()


def hala_text_dependency_alignments() -> Tuple[TextDependencyAlignment, ...]:
    return text_dependency_alignments()


def hala_text_documentation_assets() -> Tuple[TextDocumentationAsset, ...]:
    return text_documentation_assets()


def hala_text_stage_checklist() -> Tuple[TextStageChecklistItem, ...]:
    return text_stage_checklist()


def hala_text_evaluate_acceptance(*, public_only: bool = False) -> TextAcceptanceEvaluation:
    return text_evaluate_acceptance(public_only=public_only)


def hala_text_foundation_packet() -> TextFoundationPacket:
    return text_foundation_packet()


def hala_text_foundation_workspace_entry() -> TextFoundationWorkspaceEntry:
    return text_foundation_workspace_entry()


def hala_text_foundation_workspace_entry_catalog_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    corpus_id: str,
) -> Optional[TextCorpusCatalogEntry]:
    return text_foundation_workspace_entry_catalog_find(entry, corpus_id)


def hala_text_foundation_workspace_entry_task_sheet_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    task_id: str,
) -> Optional[LiteratureParsingTask]:
    return text_foundation_workspace_entry_task_sheet_find(entry, task_id)


def hala_text_foundation_workspace_entry_term_alias_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    term_id: str,
) -> Optional[TermAliasRecord]:
    return text_foundation_workspace_entry_term_alias_find(entry, term_id)


def hala_text_foundation_workspace_entry_relation_sample_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    sample_id: str,
) -> Optional[EntityRelationSample]:
    return text_foundation_workspace_entry_relation_sample_find(entry, sample_id)


def hala_text_foundation_workspace_entry_template_asset_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    template_id: str,
) -> Optional[TextTemplateAsset]:
    return text_foundation_workspace_entry_template_asset_find(entry, template_id)


def hala_text_foundation_workspace_entry_runtime_binding_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    binding_id: str,
) -> Optional[TextRuntimeBinding]:
    return text_foundation_workspace_entry_runtime_binding_find(entry, binding_id)


def hala_text_foundation_workspace_entry_capability_commitment_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    capability_id: str,
) -> Optional[TextCapabilityCommitment]:
    return text_foundation_workspace_entry_capability_commitment_find(entry, capability_id)


def hala_text_foundation_workspace_entry_promotion_milestone_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    milestone_id: str,
) -> Optional[TextPromotionMilestone]:
    return text_foundation_workspace_entry_promotion_milestone_find(entry, milestone_id)


def hala_text_foundation_workspace_entry_dependency_alignment_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    relation_id: str,
) -> Optional[TextDependencyAlignment]:
    return text_foundation_workspace_entry_dependency_alignment_find(entry, relation_id)


def hala_text_foundation_workspace_entry_documentation_asset_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    document_id: str,
) -> Optional[TextDocumentationAsset]:
    return text_foundation_workspace_entry_documentation_asset_find(entry, document_id)


def hala_text_foundation_workspace_entry_external_bridge_plan_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    bridge_id: str,
) -> Optional[TextExternalBridgePlan]:
    return text_foundation_workspace_entry_external_bridge_plan_find(entry, bridge_id)


def hala_text_foundation_workspace_entry_formal_asset_return_path_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    asset_id: str,
) -> Optional[TextFormalAssetReturnPath]:
    return text_foundation_workspace_entry_formal_asset_return_path_find(entry, asset_id)


def hala_text_foundation_workspace_entry_stage_checklist_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    checklist_id: str,
) -> Optional[TextStageChecklistItem]:
    return text_foundation_workspace_entry_stage_checklist_find(entry, checklist_id)


def hala_text_foundation_workspace_entry_lexical_trace_sample_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    trace_id: str,
) -> Optional[TextLexicalTrace]:
    return text_foundation_workspace_entry_lexical_trace_sample_find(entry, trace_id)


def hala_text_foundation_workspace_entry_acceptance_case_report_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    case_id: str,
) -> Optional[TextAcceptanceCaseReport]:
    return text_foundation_workspace_entry_acceptance_case_report_find(entry, case_id)


def hala_text_foundation_workspace_entry_acceptance_gate_report_find(
    entry: Optional[TextFoundationWorkspaceEntry],
    gate_id: str,
) -> Optional[TextAcceptanceGateReport]:
    return text_foundation_workspace_entry_acceptance_gate_report_find(entry, gate_id)


__all__ = [
    "TEXT_FOUNDATION_PACKET",
    "TEXT_FOUNDATION_STAGE",
    "TEXT_FOUNDATION_VERSION",
    "TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND",
    "TEXT_FOUNDATION_WORKSPACE_ENTRY_ID",
    "TextAcceptanceCase",
    "TextAcceptanceCaseReport",
    "TextAcceptanceEvaluation",
    "TextAcceptanceGate",
    "TextAcceptanceGateReport",
    "TextCommitmentLevel",
    "TextCorpusCatalogEntry",
    "TextEncodingKind",
    "TextEncodingProbe",
    "TextFormalObject",
    "TextObjectSemanticContract",
    "TextFormatKind",
    "TextLexicalTokenKind",
    "TextSubwordPieceKind",
    "TextLexicalToken",
    "TextLexicalTrace",
    "TextSubwordPiece",
    "TextSubwordTokenization",
    "TextRetrievalDocument",
    "TextInvertedIndexTerm",
    "TextInvertedIndexPosting",
    "TextBM25Hit",
    "TextBM25Alignment",
    "TextRelationSeedEntity",
    "TextRelationSeed",
    "TextRelationSeeding",
    "TextFoundationPacket",
    "TextFoundationWorkspaceEntry",
    "TextGateDimension",
    "TextTemplateAsset",
    "TextRuntimeBinding",
    "TextWorkflowService",
    "TextFoundationAlignmentEntry",
    "TextAcceptanceThresholdEntry",
    "TextBridgePolicyEntry",
    "TextCapabilityCommitment",
    "TextPromotionMilestone",
    "TextExternalBridgePlan",
    "TextFormalAssetReturnPath",
    "TextDependencyAlignment",
    "TextDocumentationAsset",
    "TextStageChecklistItem",
    "TextIntakeReport",
    "LiteratureParsingTask",
    "EntityRelationSample",
    "TermAliasRecord",
    "TextWorkflowContract",
    "detect_text_encoding",
    "entity_relation_sample_set",
    "literature_parsing_task_sheet",
    "build_text_lexical_trace",
    "build_text_subword_tokenization",
    "align_text_bm25_query",
    "seed_text_entity_relations",
    "read_text_intake_report",
    "read_text_lexical_trace",
    "read_text_subword_tokenization",
    "read_text_relation_seeding",
    "run_text_acceptance_case",
    "scan_text_corpus_entry",
    "scan_text_corpus_catalog",
    "term_alias_glossary",
    "text_acceptance_gates",
    "text_evaluate_acceptance",
    "text_acceptance_suite",
    "text_corpus_catalog",
    "text_formal_objects",
    "text_object_semantic_contracts",
    "text_foundation_packet",
    "text_foundation_workspace_entry",
    "text_foundation_workspace_entry_catalog_find",
    "text_foundation_workspace_entry_task_sheet_find",
    "text_foundation_workspace_entry_term_alias_find",
    "text_foundation_workspace_entry_relation_sample_find",
    "text_foundation_workspace_entry_template_asset_find",
    "text_foundation_workspace_entry_runtime_binding_find",
    "text_foundation_workspace_entry_capability_commitment_find",
    "text_foundation_workspace_entry_promotion_milestone_find",
    "text_foundation_workspace_entry_dependency_alignment_find",
    "text_foundation_workspace_entry_documentation_asset_find",
    "text_foundation_workspace_entry_external_bridge_plan_find",
    "text_foundation_workspace_entry_formal_asset_return_path_find",
    "text_foundation_workspace_entry_stage_checklist_find",
    "text_foundation_workspace_entry_lexical_trace_sample_find",
    "text_foundation_workspace_entry_acceptance_case_report_find",
    "text_foundation_workspace_entry_acceptance_gate_report_find",
    "text_template_assets",
    "text_runtime_bindings",
    "text_workflow_services",
    "text_shared_foundation_entries",
    "text_acceptance_threshold_entries",
    "text_external_bridge_policy_entries",
    "text_foundation_packet_acceptance_case_ids",
    "text_foundation_packet_acceptance_cases",
    "text_foundation_supplemental_acceptance_case_ids",
    "text_foundation_supplemental_acceptance_cases",
    "text_foundation_packet_acceptance_gate_ids",
    "text_foundation_packet_acceptance_gates",
    "text_foundation_supplemental_acceptance_gate_ids",
    "text_foundation_supplemental_acceptance_gates",
    "text_foundation_packet_lexical_trace_ids",
    "text_foundation_packet_lexical_trace_samples",
    "text_foundation_supplemental_lexical_trace_ids",
    "text_foundation_supplemental_lexical_trace_samples",
    "text_hardware_evaluation_lanes",
    "text_capability_commitments",
    "text_promotion_milestones",
    "text_external_bridge_plans",
    "text_formal_asset_return_paths",
    "text_dependency_alignments",
    "text_documentation_assets",
    "text_stage_checklist",
    "text_rule_lexical_trace_samples",
    "text_workflow_contracts",
    "hala_text_detect_encoding",
    "hala_text_build_lexical_trace",
    "hala_text_read_lexical_trace",
    "hala_text_build_subword_tokenization",
    "hala_text_read_subword_tokenization",
    "hala_text_align_bm25_query",
    "hala_text_seed_entity_relations",
    "hala_text_read_relation_seeding",
    "hala_text_rule_lexical_trace_samples",
    "hala_text_read_intake_report",
    "hala_text_run_acceptance_case",
    "hala_text_scan_corpus_entry",
    "hala_text_scan_corpus_catalog",
    "hala_text_corpus_catalog",
    "hala_text_literature_parsing_task_sheet",
    "hala_text_term_alias_glossary",
    "hala_text_entity_relation_sample_set",
    "hala_text_acceptance_suite",
    "hala_text_formal_objects",
    "hala_text_object_semantic_contracts",
    "hala_text_workflow_contracts",
    "hala_text_acceptance_gates",
    "hala_text_template_assets",
    "hala_text_runtime_bindings",
    "hala_text_workflow_services",
    "hala_text_shared_foundation_entries",
    "hala_text_acceptance_threshold_entries",
    "hala_text_external_bridge_policy_entries",
    "hala_text_foundation_packet_acceptance_case_ids",
    "hala_text_foundation_packet_acceptance_cases",
    "hala_text_foundation_supplemental_acceptance_case_ids",
    "hala_text_foundation_supplemental_acceptance_cases",
    "hala_text_foundation_packet_acceptance_gate_ids",
    "hala_text_foundation_packet_acceptance_gates",
    "hala_text_foundation_supplemental_acceptance_gate_ids",
    "hala_text_foundation_supplemental_acceptance_gates",
    "hala_text_foundation_packet_lexical_trace_ids",
    "hala_text_foundation_packet_lexical_trace_samples",
    "hala_text_foundation_supplemental_lexical_trace_ids",
    "hala_text_foundation_supplemental_lexical_trace_samples",
    "hala_text_hardware_evaluation_lanes",
    "hala_text_capability_commitments",
    "hala_text_promotion_milestones",
    "hala_text_external_bridge_plans",
    "hala_text_formal_asset_return_paths",
    "hala_text_dependency_alignments",
    "hala_text_documentation_assets",
    "hala_text_stage_checklist",
    "hala_text_evaluate_acceptance",
    "hala_text_foundation_packet",
    "hala_text_foundation_workspace_entry",
    "hala_text_foundation_workspace_entry_catalog_find",
    "hala_text_foundation_workspace_entry_task_sheet_find",
    "hala_text_foundation_workspace_entry_term_alias_find",
    "hala_text_foundation_workspace_entry_relation_sample_find",
    "hala_text_foundation_workspace_entry_template_asset_find",
    "hala_text_foundation_workspace_entry_runtime_binding_find",
    "hala_text_foundation_workspace_entry_capability_commitment_find",
    "hala_text_foundation_workspace_entry_promotion_milestone_find",
    "hala_text_foundation_workspace_entry_dependency_alignment_find",
    "hala_text_foundation_workspace_entry_documentation_asset_find",
    "hala_text_foundation_workspace_entry_external_bridge_plan_find",
    "hala_text_foundation_workspace_entry_formal_asset_return_path_find",
    "hala_text_foundation_workspace_entry_stage_checklist_find",
    "hala_text_foundation_workspace_entry_lexical_trace_sample_find",
    "hala_text_foundation_workspace_entry_acceptance_case_report_find",
    "hala_text_foundation_workspace_entry_acceptance_gate_report_find",
]
