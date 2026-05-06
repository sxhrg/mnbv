"""Foundation-frozen market data access contracts for HaLa finance."""

from __future__ import annotations

import json
import math
from dataclasses import dataclass, fields, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple

from hala._paths import hala_resolve_path
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity


HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION = 1
HALA_FINANCE_MARKET_DATA_VERSION_TAG = "hala.finance.market_data.foundation.v1"
HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET = "P1-FIN-MARKET-DATA-001"

_MARKET_DATA_PUBLIC_CAPABILITIES = (
    "unified_ingestion_csv_tsv_vendor_snapshot",
    "columnar_asset_parquet_arrow_interop",
    "market_data_catalog_asset",
    "trading_calendar_service",
    "dataset_access_grant_registry",
    "market_data_access_strategy_registry",
    "yield_curve_panel_warehouse",
    "factor_library_asset",
    "factor_exposure_report_asset",
    "diagnostics_and_version_trace",
    "market_data_foundation_readiness",
    "market_data_foundation_packet",
)

_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES = (
    "missing_value_repair_evaluation_lane",
    "outlier_clipping_evaluation_lane",
    "corporate_action_adjustment_benchmark_lane",
    "volatility_surface_interpolation_benchmark_lane",
    "yield_curve_fitting_bridge_evaluation",
    "avx2_column_return_lane",
    "avx512_pricing_and_greeks_lane",
    "cuda_monte_carlo_parallel_lane",
    "quantlib_workflow_reference_lane",
    "statsmodels_object_hint_reference_lane",
    "zipline_capability_threshold_lane",
    "external_bridge_exit_plan",
)

_MARKET_DATA_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff",
    "scheduler.simd_gpu_dispatch",
)

_MARKET_DATA_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_MARKET_DATA_REFERENCE_PROFILES = (
    "quantlib_workflow_reference",
    "statsmodels_object_hint_reference",
    "zipline_capability_threshold",
)

_MARKET_DATA_SHARED_FOUNDATION_ALIGNMENT = {
    "runtime_error_model": "hala.core.foundation.DiagnosticRecord",
    "allocator_and_object_pool": "shared reusable market-data cache groups",
    "array_tensor_sparse_container": "columnar assets plus sparse diagnostics tags",
    "numeric_special_core": "self-owned curve and surface baseline without private exception semantics",
    "optim_and_autodiff": "curve fitting and calibration escalation target",
    "task_scheduler_simd_gpu": "single scheduling and hardware promotion policy",
}

_MARKET_DATA_WORKFLOW_EXECUTION_TARGETS = {
    "market_data_access_and_permission_management": "task_scheduler",
    "sequence_cleaning_and_feature_construction": "desktop_shell.workspace",
    "pricing_and_calibration_experiments": "project_space",
}

_MARKET_DATA_GOVERNANCE_FREEZE_ASSET = "foundation_readiness/market_data_governance_freeze"
_MARKET_DATA_FOUNDATION_READINESS_ASSET = "foundation_readiness/market_data_foundation_readiness"
_MARKET_DATA_FIRST_USABLE_READINESS_ASSET = (
    "first_usable_readiness/market_data_first_usable_readiness"
)
_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_ASSET = "market_data_directory/access_strategy_registry"
_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ASSET = (
    "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle"
)
_MARKET_DATA_WORKFLOW_SESSION_BUNDLE_ARCHIVE_ASSET = (
    "market_data_directory/workflow_session_asset_bundle/archive"
)
_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_ASSET = (
    "market_data_directory/market_data_directory_refresh_bundle"
)
_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_ASSET = (
    "fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle"
)
_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_ASSET = (
    "factor_research/factor_library/factor_library_trace_bundle"
)
_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_ASSET = (
    "factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle"
)
_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ANCHOR_DATE = "2026-03-22"
_MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE = "2026-03-22"
_MARKET_DATA_PRICING_PUBLIC_SAMPLE_ROLE_ID = "financial_engineering_algorithm_engineer"
_MARKET_DATA_SEQUENCE_PUBLIC_SAMPLE_ROLE_ID = "quant_researcher"
_MARKET_DATA_OPTION_PUBLIC_SAMPLE_ASSET = "public_samples/option_research_us_equity_surface"
_MARKET_DATA_FIXED_INCOME_PUBLIC_SAMPLE_ASSET = "public_samples/fixed_income_cny_curve_pack"
_MARKET_DATA_PERMISSIONED_PIPELINE_PUBLIC_SAMPLE_ASSET = (
    "public_samples/permissioned_tick_to_feature_pipeline"
)
_MARKET_DATA_FOUNDATION_EXPECTED_FORMAL_OBJECTS = (
    "market_data_catalog",
    "trading_calendar_service",
    "dataset_access_grant",
    "market_data_access_strategy",
    "yield_curve_panel_warehouse",
    "factor_library",
    "factor_exposure_report",
)
_MARKET_DATA_FOUNDATION_FORMAL_OBJECT_BINDINGS = (
    ("market_data_catalog", "market_data_catalog"),
    ("trading_calendar_service", "trading_calendar_service"),
    ("dataset_access_grant", "dataset_access_registry"),
    ("market_data_access_strategy", "market_data_access_strategy_registry"),
    ("yield_curve_panel_warehouse", "yield_curve_panel_warehouse"),
    ("factor_library", "factor_library"),
    ("factor_exposure_report", "factor_exposure_report"),
)
_MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS = (
    "market_data_access_and_permission_management",
    "sequence_cleaning_and_feature_construction",
    "pricing_and_calibration_experiments",
)
_MARKET_DATA_FOUNDATION_EXPECTED_STAGE_DELIVERABLES = (
    "freeze_function_contracts",
    "freeze_performance_profile",
    "freeze_diagnostics_archive",
    "freeze_documentation_contract",
    "freeze_readiness_report",
    "freeze_calendar_template",
    "freeze_factor_bundle_template",
    "freeze_option_public_sample",
    "freeze_rates_public_sample",
    "freeze_permissioned_pipeline_sample",
    "freeze_bridge_exit_plan",
)
_MARKET_DATA_FOUNDATION_EXPECTED_ACCEPTANCE_CASES = (
    "option_research_us_equity_surface",
    "fixed_income_cny_curve_pack",
    "permissioned_tick_to_feature_pipeline",
    "corporate_action_adjustment_benchmark",
    "volatility_surface_interpolation_benchmark",
    "yield_curve_fitting_bridge_validation",
)
_MARKET_DATA_FOUNDATION_EXPECTED_PUBLIC_SAMPLE_ASSETS = (
    "public_samples/option_research_us_equity_surface",
    "public_samples/fixed_income_cny_curve_pack",
    "public_samples/permissioned_tick_to_feature_pipeline",
)
_MARKET_DATA_FOUNDATION_EXPECTED_FORMAT_CONTRACTS = (
    "csv_tsv_ingestion_contract",
    "vendor_snapshot_ingestion_contract",
    "parquet_arrow_columnar_contract",
    "hdf5_scenario_cache_contract",
)
_MARKET_DATA_FOUNDATION_EXPECTED_PERFORMANCE_PROFILES = (
    "throughput_memory_baseline",
    "volatility_surface_interpolation_benchmark",
    "yield_curve_fitting_bridge_profile",
    "hardware_promotion_policy",
)
_MARKET_DATA_FOUNDATION_EXPECTED_RETURN_PATHS = (
    "market_data_directory_refresh_bundle",
    "trading_calendar_schedule_feedback_bundle",
    "yield_curve_panel_trace_bundle",
    "factor_library_trace_bundle",
    "factor_exposure_report_trace_bundle",
)
_MARKET_DATA_FOUNDATION_EXPECTED_RECLAIM_POINTS = (
    "runtime_error_model",
    "allocator_object_pool",
    "tensor_sparse_container",
    "numeric_special_core",
    "optim_autodiff",
    "scheduler_simd_gpu",
)
_MARKET_DATA_WORKFLOW_ENTRY_COVERAGE: Mapping[str, Tuple[str, ...]] = {
    "market_data_access_and_permission_management": (
        "historical_equity_1d_bars_cn_a",
        "macro_indicator_monthly_cn_cpi",
        "futures_tick_trades_cffex_if",
        "options_l2_order_book_sse50etf",
        "cny_irs_yield_curve_panel",
        "cn_equity_style_factor_pack",
    ),
    "sequence_cleaning_and_feature_construction": (
        "historical_equity_1d_bars_cn_a",
        "macro_indicator_monthly_cn_cpi",
        "futures_tick_trades_cffex_if",
        "cn_equity_style_factor_pack",
    ),
    "pricing_and_calibration_experiments": (
        "futures_tick_trades_cffex_if",
        "options_l2_order_book_sse50etf",
        "cny_irs_yield_curve_panel",
        "cn_equity_style_factor_pack",
    ),
}


class MarketDataStage(str, Enum):
    FOUNDATION_FROZEN = "foundation_frozen"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class MarketDataCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class MarketDataGateDimension(str, Enum):
    FUNCTIONAL_COVERAGE = "functional_coverage"
    PRICING_CORRECTNESS_AND_NUMERICAL_STABILITY = "pricing_correctness_and_numerical_stability"
    RISK_CONSISTENCY = "risk_consistency"
    THROUGHPUT_AND_MEMORY_EFFICIENCY = "throughput_and_memory_efficiency"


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


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _session_in_window(value: str, start: str, end: str) -> bool:
    return start <= value <= end


def _market_data_float_close(left: float, right: float, tolerance: float) -> bool:
    return abs(float(left) - float(right)) <= tolerance


def _market_data_coverage_ratio(actual_ids: Sequence[str], expected_ids: Sequence[str]) -> float:
    if not expected_ids:
        return 1.0
    actual = {str(item) for item in actual_ids}
    expected = {str(item) for item in expected_ids}
    return len(actual & expected) / float(len(expected))


def _normalize_market_data_token(value: str) -> str:
    normalized: list[str] = []
    previous_was_separator = True
    for character in value.strip().lower():
        if character.isalnum():
            normalized.append(character)
            previous_was_separator = False
        elif not previous_was_separator:
            normalized.append("_")
            previous_was_separator = True
    if normalized and normalized[-1] == "_":
        normalized.pop()
    return "".join(normalized)


def _market_data_storage_layout_contains_format(storage_layout: str, format_name: str) -> bool:
    layout_token = _normalize_market_data_token(storage_layout)
    format_token = _normalize_market_data_token(format_name)
    if not layout_token or not format_token:
        return False
    return format_token in layout_token.split("_")


@dataclass(frozen=True)
class MarketDataCatalogEntry:
    entry_id: str
    data_kind: str
    provider: str
    permission_scope: str
    formats: Tuple[str, ...]
    asset_path: str
    latest_version_tag: str
    diagnostic_asset: str
    lineage_asset: str

    def supports_format(self, format_name: str) -> bool:
        normalized = _normalize_market_data_token(format_name)
        return any(_normalize_market_data_token(item) == normalized for item in self.formats)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCatalogComparison:
    left_entry_id: str
    right_entry_id: str
    same_data_kind: bool
    shared_formats: Tuple[str, ...]
    left_only_formats: Tuple[str, ...]
    right_only_formats: Tuple[str, ...]
    permission_scope_pair: Tuple[str, str]
    latest_version_pair: Tuple[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCatalogAsset:
    asset_id: str
    display_name: str
    entries: Tuple[MarketDataCatalogEntry, ...]
    comparison_keys: Tuple[str, ...]
    archive_formats: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "market_data_directory/catalog_asset"

    def find_entry(self, entry_id: str) -> Optional[MarketDataCatalogEntry]:
        normalized = _normalize_market_data_token(entry_id)
        for entry in self.entries:
            if _normalize_market_data_token(entry.entry_id) == normalized:
                return entry
        return None

    def entries_for_format(self, format_name: str) -> Tuple[MarketDataCatalogEntry, ...]:
        return tuple(entry for entry in self.entries if entry.supports_format(format_name))

    def entries_for_data_kind(self, data_kind: str) -> Tuple[MarketDataCatalogEntry, ...]:
        normalized = _normalize_market_data_token(data_kind)
        return tuple(entry for entry in self.entries if _normalize_market_data_token(entry.data_kind) == normalized)

    def entries_for_permission(self, permission_scope: str) -> Tuple[MarketDataCatalogEntry, ...]:
        normalized = _normalize_market_data_token(permission_scope)
        return tuple(
            entry
            for entry in self.entries
            if _normalize_market_data_token(entry.permission_scope) == normalized
        )

    def compare_entries(self, left_entry_id: str, right_entry_id: str) -> Optional[MarketDataCatalogComparison]:
        left = self.find_entry(left_entry_id)
        right = self.find_entry(right_entry_id)
        if left is None or right is None:
            return None
        left_formats = {item.lower() for item in left.formats}
        right_formats = {item.lower() for item in right.formats}
        return MarketDataCatalogComparison(
            left_entry_id=left.entry_id,
            right_entry_id=right.entry_id,
            same_data_kind=left.data_kind == right.data_kind,
            shared_formats=tuple(sorted(left_formats & right_formats)),
            left_only_formats=tuple(sorted(left_formats - right_formats)),
            right_only_formats=tuple(sorted(right_formats - left_formats)),
            permission_scope_pair=(left.permission_scope, right.permission_scope),
            latest_version_pair=(left.latest_version_tag, right.latest_version_tag),
        )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataDirectoryArchiveManifest:
    asset_id: str
    asset_path: str
    catalog_asset_path: str
    comparison_keys: Tuple[str, ...]
    archive_formats: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    entry_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAssetSnapshot:
    snapshot_id: str
    asset_path: Optional[str]
    source_path: str
    json_payload: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAssetSyncStatus:
    snapshot_id: str
    asset_path: Optional[str]
    source_path: str
    exists: bool
    in_sync: bool
    drift_fields: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFoundationAssetValidation:
    snapshot_id: str
    source_path: str
    exists: bool
    valid_json: bool
    packet_matches: bool
    stage_matches: bool
    schema_version_matches: bool
    version_tag_matches: bool
    formal_object_ids_match: bool
    formal_object_asset_paths_match: bool
    validated_formal_object_ids: Tuple[str, ...]
    missing_formal_object_ids: Tuple[str, ...]
    drift_fields: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DatasetAccessGrant:
    grant_id: str
    entry_id: str
    role_id: str
    purpose: str
    permission_scope: str
    workflow_id: str
    valid_from: str
    valid_until: str
    workspace_target: str
    diagnostic_asset: str
    lineage_asset: str

    def matches(self, entry_id: str, role_id: str, purpose: str, session_date: str) -> bool:
        if self.entry_id != entry_id:
            return False
        if self.role_id != role_id:
            return False
        if self.purpose != purpose:
            return False
        return _session_in_window(session_date, self.valid_from, self.valid_until)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAccessDecision:
    requested_entry_id: str
    role_id: str
    purpose: str
    session_date: str
    authorized: bool
    matched_grant_id: Optional[str]
    permission_scope: Optional[str]
    workflow_id: Optional[str]
    requested_format: Optional[str]
    format_contract_id: Optional[str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataWorkflowAccessRequest:
    entry_id: str
    purpose: str
    requested_format: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataWorkflowAccessProfile:
    profile_id: str
    workflow_id: str
    role_id: str
    requests: Tuple[MarketDataWorkflowAccessRequest, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAccessStrategyContract:
    strategy_id: str
    workflow_id: str
    role_id: str
    workflow_binding_id: str
    access_profile_id: str
    calendar_id: str
    directory_asset_id: str
    access_registry_id: str
    required_objects: Tuple[str, ...]
    workflow_outputs: Tuple[str, ...]
    required_permission_scopes: Tuple[str, ...]
    requested_entry_ids: Tuple[str, ...]
    requested_purposes: Tuple[str, ...]
    requested_formats: Tuple[str, ...]
    format_contract_ids: Tuple[str, ...]
    served_assets: Tuple[str, ...]
    workspace_target: Optional[str]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAccessStrategyRegistry:
    asset_id: str
    strategies: Tuple[MarketDataAccessStrategyContract, ...]
    workflow_ids: Tuple[str, ...]
    role_ids: Tuple[str, ...]
    calendar_ids: Tuple[str, ...]
    access_registry_id: str
    workflow_coverage_ratio: float
    audit_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = _MARKET_DATA_ACCESS_STRATEGY_REGISTRY_ASSET

    def find_contract(self, strategy_id: str) -> Optional[MarketDataAccessStrategyContract]:
        normalized = _normalize_market_data_token(strategy_id)
        for contract in self.strategies:
            if _normalize_market_data_token(contract.strategy_id) == normalized:
                return contract
        return None

    def for_workflow_role(
        self,
        workflow_id: str,
        role_id: str,
    ) -> Optional[MarketDataAccessStrategyContract]:
        workflow_token = _normalize_market_data_token(workflow_id)
        role_token = _normalize_market_data_token(role_id)
        for contract in self.strategies:
            if _normalize_market_data_token(contract.workflow_id) != workflow_token:
                continue
            if _normalize_market_data_token(contract.role_id) != role_token:
                continue
            return contract
        return None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DatasetAccessGrantRegistry:
    asset_id: str
    grants: Tuple[DatasetAccessGrant, ...]
    workflow_bindings: Tuple[str, ...]
    covered_entries: Tuple[str, ...]
    uncovered_entries: Tuple[str, ...]
    roles: Tuple[str, ...]
    permission_scopes: Tuple[str, ...]
    catalog_entry_coverage_ratio: float
    audit_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "market_data_directory/dataset_access_grant_registry"

    def find_grant(self, grant_id: str) -> Optional[DatasetAccessGrant]:
        for grant in self.grants:
            if grant.grant_id == grant_id:
                return grant
        return None

    def grants_for_entry(self, entry_id: str) -> Tuple[DatasetAccessGrant, ...]:
        return tuple(grant for grant in self.grants if grant.entry_id == entry_id)

    def grants_for_role(self, role_id: str) -> Tuple[DatasetAccessGrant, ...]:
        return tuple(grant for grant in self.grants if grant.role_id == role_id)

    def grants_for_permission(self, permission_scope: str) -> Tuple[DatasetAccessGrant, ...]:
        return tuple(grant for grant in self.grants if grant.permission_scope == permission_scope)

    def covers_entry(self, entry_id: str) -> bool:
        return entry_id in self.covered_entries

    def authorize(
        self,
        entry_id: str,
        role_id: str,
        purpose: str,
        session_date: str,
        requested_format: Optional[str] = None,
    ) -> MarketDataAccessDecision:
        for grant in self.grants:
            if grant.matches(entry_id, role_id, purpose, session_date):
                catalog_entry = hala_finance_market_data_catalog_entry_find(grant.entry_id)
                if catalog_entry is None:
                    return MarketDataAccessDecision(
                        requested_entry_id=entry_id,
                        role_id=role_id,
                        purpose=purpose,
                        session_date=session_date,
                        authorized=False,
                        matched_grant_id=grant.grant_id,
                        permission_scope=grant.permission_scope,
                        workflow_id=grant.workflow_id,
                        requested_format=requested_format,
                        format_contract_id=None,
                        diagnostics=(
                            _warning(
                                "HALA_FINANCE_MARKET_DATA_ACCESS_ENTRY_NOT_FOUND",
                                "dataset access grant matched, but the frozen catalog entry is missing",
                                entry_id=entry_id,
                                role_id=role_id,
                                purpose=purpose,
                                grant_id=grant.grant_id,
                                workflow_id=grant.workflow_id,
                            ),
                        ),
                    )
                format_contract = None
                if requested_format:
                    if not catalog_entry.supports_format(requested_format):
                        return MarketDataAccessDecision(
                            requested_entry_id=entry_id,
                            role_id=role_id,
                            purpose=purpose,
                            session_date=session_date,
                            authorized=False,
                            matched_grant_id=grant.grant_id,
                            permission_scope=grant.permission_scope,
                            workflow_id=grant.workflow_id,
                            requested_format=requested_format,
                            format_contract_id=None,
                            diagnostics=(
                                _warning(
                                    "HALA_FINANCE_MARKET_DATA_ACCESS_FORMAT_UNSUPPORTED",
                                    "dataset access grant matched, but the requested format is not supported by the frozen catalog entry",
                                    entry_id=entry_id,
                                    role_id=role_id,
                                    purpose=purpose,
                                    requested_format=requested_format,
                                    grant_id=grant.grant_id,
                                    workflow_id=grant.workflow_id,
                                ),
                            ),
                        )
                    format_contract = _market_data_format_contract_for_request(
                        catalog_entry,
                        requested_format,
                    )
                    if format_contract is None:
                        return MarketDataAccessDecision(
                            requested_entry_id=entry_id,
                            role_id=role_id,
                            purpose=purpose,
                            session_date=session_date,
                            authorized=False,
                            matched_grant_id=grant.grant_id,
                            permission_scope=grant.permission_scope,
                            workflow_id=grant.workflow_id,
                            requested_format=requested_format,
                            format_contract_id=None,
                            diagnostics=(
                                _warning(
                                    "HALA_FINANCE_MARKET_DATA_ACCESS_FORMAT_CONTRACT_MISSING",
                                    "dataset access grant matched, but the requested format does not resolve to a frozen format contract for this data kind",
                                    entry_id=entry_id,
                                    role_id=role_id,
                                    purpose=purpose,
                                    requested_format=requested_format,
                                    data_kind=catalog_entry.data_kind,
                                    grant_id=grant.grant_id,
                                    workflow_id=grant.workflow_id,
                                ),
                            ),
                        )
                return MarketDataAccessDecision(
                    requested_entry_id=entry_id,
                    role_id=role_id,
                    purpose=purpose,
                    session_date=session_date,
                    authorized=True,
                    matched_grant_id=grant.grant_id,
                    permission_scope=grant.permission_scope,
                    workflow_id=grant.workflow_id,
                    requested_format=requested_format,
                    format_contract_id=(
                        format_contract.format_id if format_contract is not None else None
                    ),
                    diagnostics=(
                        _info(
                            "HALA_FINANCE_MARKET_DATA_ACCESS_GRANTED",
                            "dataset access is authorized by the frozen grant registry",
                            grant_id=grant.grant_id,
                            workflow_id=grant.workflow_id,
                            requested_format=requested_format,
                        ),
                    ),
                )
        return MarketDataAccessDecision(
            requested_entry_id=entry_id,
            role_id=role_id,
            purpose=purpose,
            session_date=session_date,
            authorized=False,
            matched_grant_id=None,
            permission_scope=None,
            workflow_id=None,
            requested_format=requested_format,
            format_contract_id=None,
            diagnostics=(
                _warning(
                    "HALA_FINANCE_MARKET_DATA_ACCESS_DENIED",
                    "no frozen dataset access grant matches the requested entry, role, purpose, and session date",
                    entry_id=entry_id,
                    role_id=role_id,
                    purpose=purpose,
                    requested_format=requested_format,
                ),
            ),
        )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarSession:
    session_date: str
    open_time: str
    close_time: str
    session_kind: str
    settlement_cutoff: str
    timezone: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarRollWindow:
    anchor_date: str
    effective_session_date: Optional[str]
    previous_session_date: Optional[str]
    next_session_date: Optional[str]
    settlement_cutoff: Optional[str]
    workflow_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarWorkflowSchedule:
    workflow_id: str
    anchor_date: str
    effective_session_date: Optional[str]
    previous_session_date: Optional[str]
    next_session_date: Optional[str]
    settlement_cutoff: Optional[str]
    workspace_target: Optional[str]
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarService:
    calendar_id: str
    exchange: str
    timezone: str
    sessions: Tuple[TradingCalendarSession, ...]
    workflow_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "market_data_directory/trading_calendar_service"

    def is_session(self, session_date: str) -> bool:
        return any(session.session_date == session_date for session in self.sessions)

    def find_session(self, session_date: str) -> Optional[TradingCalendarSession]:
        for session in self.sessions:
            if session.session_date == session_date:
                return session
        return None

    def session_on_or_after(self, session_date: str) -> Optional[TradingCalendarSession]:
        for session in self.sessions:
            if session.session_date >= session_date:
                return session
        return None

    def next_session(self, session_date: str) -> Optional[TradingCalendarSession]:
        for session in self.sessions:
            if session.session_date > session_date:
                return session
        return None

    def previous_session(self, session_date: str) -> Optional[TradingCalendarSession]:
        previous = None
        for session in self.sessions:
            if session.session_date < session_date:
                previous = session
            else:
                break
        return previous

    def session_span(self, start_date: str, end_date: str) -> Tuple[TradingCalendarSession, ...]:
        return tuple(session for session in self.sessions if start_date <= session.session_date <= end_date)

    def roll_window(self, anchor_date: str) -> TradingCalendarRollWindow:
        effective = self.find_session(anchor_date)
        diagnostics = []
        if effective is None:
            effective = self.session_on_or_after(anchor_date)
            diagnostics.append(
                _warning(
                    "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD",
                    "anchor date is not a trading session and was rolled forward to the next session",
                    anchor_date=anchor_date,
                    effective_session_date=effective.session_date if effective is not None else None,
                )
            )
        else:
            diagnostics.append(
                _info(
                    "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY",
                    "anchor date is already a trading session",
                    anchor_date=anchor_date,
                )
            )
        if effective is None:
            diagnostics.append(
                _warning(
                    "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING",
                    "no session is available on or after the requested anchor date",
                    anchor_date=anchor_date,
                )
            )
            return TradingCalendarRollWindow(
                anchor_date=anchor_date,
                effective_session_date=None,
                previous_session_date=None,
                next_session_date=None,
                settlement_cutoff=None,
                workflow_bindings=self.workflow_bindings,
                diagnostics=tuple(diagnostics),
            )
        previous = self.previous_session(effective.session_date)
        next_session = self.next_session(effective.session_date)
        return TradingCalendarRollWindow(
            anchor_date=anchor_date,
            effective_session_date=effective.session_date,
            previous_session_date=previous.session_date if previous is not None else None,
            next_session_date=next_session.session_date if next_session is not None else None,
            settlement_cutoff=effective.settlement_cutoff,
            workflow_bindings=self.workflow_bindings,
            diagnostics=tuple(diagnostics),
        )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class YieldCurvePanelVersion:
    version_id: str
    asof_date: str
    source_batch: str
    diagnostic_status: str
    lineage_hash: str
    storage_layout: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class YieldCurvePanelWarehouse:
    warehouse_id: str
    curve_family: str
    currency: str
    versions: Tuple[YieldCurvePanelVersion, ...]
    metadata_asset: str
    diagnostics_asset: str
    lineage_asset: str
    unit: str
    storage_layout: str
    interpolation_policy: str
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "fixed_income/yield_curve_panel_warehouse"

    def latest_version(self) -> YieldCurvePanelVersion:
        return self.versions[-1]

    def find_version(self, version_id: str) -> Optional[YieldCurvePanelVersion]:
        for version in self.versions:
            if version.version_id == version_id:
                return version
        return None

    def version_on_or_before(self, asof_date: str) -> Optional[YieldCurvePanelVersion]:
        matched = None
        for version in self.versions:
            if version.asof_date <= asof_date:
                matched = version
            else:
                break
        return matched

    def diagnostic_status_counts(self) -> Dict[str, int]:
        counts: Dict[str, int] = {}
        for version in self.versions:
            counts[version.diagnostic_status] = counts.get(version.diagnostic_status, 0) + 1
        return counts

    def versions_for_diagnostic_status(self, diagnostic_status: str) -> Tuple[YieldCurvePanelVersion, ...]:
        status_token = _normalize_market_data_token(diagnostic_status)
        return tuple(
            version
            for version in self.versions
            if _normalize_market_data_token(version.diagnostic_status) == status_token
        )

    def versions_for_storage_layout(self, storage_layout: str) -> Tuple[YieldCurvePanelVersion, ...]:
        layout_token = _normalize_market_data_token(storage_layout)
        return tuple(
            version
            for version in self.versions
            if _normalize_market_data_token(version.storage_layout) == layout_token
        )

    def archives_format(self, format_name: str) -> bool:
        return _market_data_storage_layout_contains_format(self.storage_layout, format_name)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class YieldCurvePanelDiagnosticsSummary:
    warehouse_id: str
    latest_version_id: str
    total_version_count: int
    passing_version_count: int
    warning_version_count: int
    failing_version_count: int
    metadata_asset: str
    diagnostics_asset: str
    lineage_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataYieldCurveFittingQuote:
    quote_id: str
    workflow_id: str
    version_id: str
    tenor_years: float
    zero_rate_percent: float
    source_asset: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataYieldCurveFittingQuery:
    query_id: str
    tenor_years: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataYieldCurveFittedRow:
    query_id: str
    workflow_id: str
    version_id: str
    tenor_years: float
    fitted_zero_rate_percent: float
    discount_factor: float
    lower_anchor_tenor_years: float
    upper_anchor_tenor_years: float
    interpolation_mode: str
    cross_workflow_delta_gap_bps: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataYieldCurveFittingSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    version_id: str
    workflow_count: int
    quote_count: int
    query_count: int
    fitted_row_count: int
    exact_match_count: int
    interpolated_count: int
    min_fitted_zero_rate_percent: float
    max_fitted_zero_rate_percent: float
    min_discount_factor: float
    max_discount_factor: float
    max_abs_reference_error_bps: float
    max_cross_workflow_delta_gap_bps: float
    threshold_bps: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataYieldCurveFittingResult:
    fitted_rows: Tuple[MarketDataYieldCurveFittedRow, ...]
    summary: MarketDataYieldCurveFittingSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorDefinition:
    factor_id: str
    display_name: str
    category: str
    frequency: str
    owner_role: str
    methodology_asset: str
    metadata_asset: str
    exposure_report_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorLibraryAsset:
    asset_id: str
    factor_set_id: str
    factors: Tuple[FactorDefinition, ...]
    supported_workflows: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "factor_research/factor_library"

    def find_factor(self, factor_id: str) -> Optional[FactorDefinition]:
        for factor in self.factors:
            if factor.factor_id == factor_id:
                return factor
        return None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorExposure:
    factor_id: str
    net_exposure: float
    gross_exposure: float
    diagnostic_tag: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorExposureReport:
    report_id: str
    factor_set_id: str
    universe_id: str
    asof_date: str
    methodology_version: str
    exposures: Tuple[FactorExposure, ...]
    diagnostics_asset: str
    lineage_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "factor_research/exposure_reports/latest"

    def largest_abs_exposure(self) -> float:
        if not self.exposures:
            return 0.0
        return max(abs(exposure.net_exposure) for exposure in self.exposures)

    def find_exposure(self, factor_id: str) -> Optional[FactorExposure]:
        for exposure in self.exposures:
            if exposure.factor_id == factor_id:
                return exposure
        return None

    def watch_exposures(self) -> Tuple[FactorExposure, ...]:
        return tuple(exposure for exposure in self.exposures if exposure.diagnostic_tag != "stable")

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorExposureReportSummary:
    report_id: str
    factor_set_id: str
    universe_id: str
    factor_count: int
    watch_factor_count: int
    largest_abs_exposure: float
    diagnostics_asset: str
    lineage_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorLibraryExposureBundleAsset:
    asset_id: str
    display_name: str
    workflow_id: str
    factor_library: FactorLibraryAsset
    factor_exposure_report: FactorExposureReport
    factor_exposure_report_summary: FactorExposureReportSummary
    frozen_formal_objects: Tuple[str, ...]
    factor_ids: Tuple[str, ...]
    watch_factor_ids: Tuple[str, ...]
    template_consumers: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG
    asset_path: str = "templates/factor_library_exposure_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataMissingValueRepairPolicy:
    field_name: str
    primary_strategy: str
    fallback_strategy: str
    baseline_source: str
    reset_scope: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class PermissionedTickFeatureRow:
    row_id: str
    session_date: str
    bucket_start: str
    instrument_id: str
    permission_scope: str
    last_price: Optional[float]
    spread_bps: Optional[float]
    volume_ratio_5m: Optional[float]
    microprice_bias: Optional[float]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataMissingValueRepairSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    row_count: int
    field_count: int
    missing_before_count: int
    repaired_count: int
    unresolved_count: int
    forward_fill_count: int
    backward_fill_count: int
    baseline_fill_count: int
    repaired_ratio: float
    unresolved_ratio: float
    primary_strategy: str
    fallback_strategy: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataMissingValueRepairResult:
    repaired_rows: Tuple[PermissionedTickFeatureRow, ...]
    summary: MarketDataMissingValueRepairSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataOutlierClippingPolicy:
    field_name: str
    detector: str
    lower_strategy: str
    upper_strategy: str
    mad_multiplier: float
    min_scale: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataOutlierClippingSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    row_count: int
    field_count: int
    clipped_count: int
    lower_clipped_count: int
    upper_clipped_count: int
    unchanged_count: int
    clipped_ratio: float
    detector: str
    fallback_scale_policy: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataOutlierClippingResult:
    clipped_rows: Tuple[PermissionedTickFeatureRow, ...]
    summary: MarketDataOutlierClippingSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCorporateActionEvent:
    event_id: str
    instrument_id: str
    ex_date: str
    action_type: str
    ratio_numerator: float
    ratio_denominator: float
    cash_amount: float
    currency: str
    reference_session_date: str
    reference_close_price: float
    diagnostic_code: str

    def price_and_volume_factors(self) -> Tuple[float, float]:
        if self.action_type == "split":
            if self.ratio_numerator <= 0.0 or self.ratio_denominator <= 0.0:
                raise ValueError("split ratios must be positive")
            return (self.ratio_denominator / self.ratio_numerator, self.ratio_numerator / self.ratio_denominator)
        if self.action_type == "cash_dividend":
            if self.reference_close_price <= self.cash_amount or self.reference_close_price <= 0.0:
                raise ValueError("cash dividend benchmark requires a positive reference close above cash amount")
            return ((self.reference_close_price - self.cash_amount) / self.reference_close_price, 1.0)
        raise ValueError(f"unsupported corporate action type: {self.action_type}")

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCorporateActionPriceRow:
    row_id: str
    session_date: str
    instrument_id: str
    close_price: float
    volume: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCorporateActionAdjustedRow:
    row_id: str
    session_date: str
    instrument_id: str
    raw_close_price: float
    adjusted_close_price: float
    raw_volume: float
    adjusted_volume: float
    cumulative_price_factor: float
    cumulative_volume_factor: float
    applied_event_count: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCorporateActionAdjustmentSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    event_count: int
    raw_row_count: int
    adjusted_row_count: int
    split_event_count: int
    cash_dividend_event_count: int
    rows_with_adjustments: int
    max_applied_event_count: int
    min_cumulative_price_factor: float
    max_cumulative_price_factor: float
    min_cumulative_volume_factor: float
    max_cumulative_volume_factor: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCorporateActionAdjustmentResult:
    adjusted_rows: Tuple[MarketDataCorporateActionAdjustedRow, ...]
    summary: MarketDataCorporateActionAdjustmentSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataVolatilitySurfaceNode:
    surface_id: str
    asof_date: str
    underlying_id: str
    tenor_years: float
    moneyness: float
    implied_vol: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataVolatilitySurfaceQuery:
    query_id: str
    surface_id: str
    tenor_years: float
    moneyness: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataVolatilitySurfaceInterpolatedRow:
    query_id: str
    surface_id: str
    tenor_years: float
    moneyness: float
    interpolated_vol: float
    lower_tenor_years: float
    upper_tenor_years: float
    lower_moneyness: float
    upper_moneyness: float
    interpolation_mode: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataVolatilitySurfaceInterpolationSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    node_count: int
    query_count: int
    tenor_bucket_count: int
    moneyness_bucket_count: int
    exact_match_count: int
    linear_tenor_count: int
    linear_moneyness_count: int
    bilinear_count: int
    min_interpolated_vol: float
    max_interpolated_vol: float
    max_abs_error: float
    max_relative_error: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataVolatilitySurfaceInterpolationResult:
    interpolated_rows: Tuple[MarketDataVolatilitySurfaceInterpolatedRow, ...]
    summary: MarketDataVolatilitySurfaceInterpolationSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MonteCarloPricingTaskTicket:
    ticket_id: str
    workflow_id: str
    scenario_id: str
    underlying_id: str
    curve_query_id: str
    curve_workflow_id: str
    curve_version_id: str
    factor_report_id: str
    volatility_surface_id: str
    volatility_query_id: str
    option_type: str
    exercise_style: str
    valuation_date: str
    maturity_years: float
    spot: float
    strike: float
    risk_free_rate_percent: float
    implied_vol: float
    simulation_count: int
    time_step_count: int
    antithetic: bool
    rng_seed: int
    confidence_level: float
    input_assets: Tuple[str, ...]
    report_asset: str
    diagnostics_asset: str
    lineage_asset: str
    diagnostic_code: str
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GreeksResultRow:
    greek_id: str
    estimate: float
    analytic_reference: float
    std_error: float
    abs_error: float
    relative_error: float
    bump_size: float
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class GreeksResultWarehouse:
    warehouse_id: str
    ticket_id: str
    workflow_id: str
    row_count: int
    report_asset: str
    diagnostics_asset: str
    lineage_asset: str
    archive_asset: str
    diagnostic_code: str
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MonteCarloPricingSummary:
    lane_id: str
    acceptance_case_id: str
    sample_asset: str
    simulation_count: int
    antithetic_pair_count: int
    time_step_count: int
    rng_seed: int
    confidence_level: float
    analytic_price: float
    price_estimate: float
    price_std_error: float
    confidence_interval_low: float
    confidence_interval_high: float
    price_abs_error: float
    price_relative_error: float
    max_abs_greek_error: float
    max_relative_greek_error: float
    analytic_price_in_confidence_interval: bool
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MonteCarloPricingResult:
    task_ticket: MonteCarloPricingTaskTicket
    greek_rows: Tuple[GreeksResultRow, ...]
    warehouse: GreeksResultWarehouse
    summary: MonteCarloPricingSummary

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    object_type: str
    commitment: MarketDataCommitmentLevel
    primary_workflow: str
    workspace_target: str
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: MarketDataCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAcceptanceGate:
    gate_id: str
    dimension: MarketDataGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAcceptanceCase:
    case_id: str
    scenario_name: str
    primary_workflow: str
    required_objects: Tuple[str, ...]
    metric_focus: Tuple[str, ...]
    asset_path: str
    public_sample: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataAcceptanceSuite:
    suite_id: str
    cases: Tuple[MarketDataAcceptanceCase, ...]
    gates: Tuple[MarketDataAcceptanceGate, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: MarketDataCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataBridgePlan:
    bridge_id: str
    reference_project: str
    temporary_scope: str
    self_owned_target: str
    exit_condition: str
    stage_target: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFoundationReclaimPoint:
    reclaim_id: str
    shared_layer: str
    reuse_scope: str
    owned_assets: Tuple[str, ...]
    escalation_target: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataStageDeliverable:
    deliverable_id: str
    deliverable_kind: str
    asset_path: str
    owner_workflow: str
    commitment: MarketDataCommitmentLevel
    public_sample: bool
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataDeliveryCoverage:
    function: Tuple[str, ...]
    performance: Tuple[str, ...]
    diagnostic: Tuple[str, ...]
    documentation: Tuple[str, ...]
    template: Tuple[str, ...]
    public_sample: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarServiceCoverage:
    calendar_id: str
    public_workflows: Tuple[str, ...]
    covered_workflows: Tuple[str, ...]
    uncovered_workflows: Tuple[str, ...]
    coverage_ratio: float
    evidence_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class TradingCalendarScheduleFeedbackBundle:
    asset_id: str
    asset_path: str
    anchor_date: str
    calendar_id: str
    public_workflows: Tuple[str, ...]
    schedules: Tuple[TradingCalendarWorkflowSchedule, ...]
    covered_workflows: Tuple[str, ...]
    uncovered_workflows: Tuple[str, ...]
    coverage_ratio: float
    evidence_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataWorkflowBinding:
    binding_id: str
    workflow_id: str
    calendar_id: str
    directory_asset_id: str
    access_registry_id: str
    required_permission_scopes: Tuple[str, ...]
    served_assets: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataWorkflowSessionAssetBundle:
    bundle_id: str
    asset_path: str
    workflow_id: str
    role_id: str
    anchor_date: str
    effective_session_date: Optional[str]
    schedule: TradingCalendarWorkflowSchedule
    catalog_entries: Tuple[MarketDataCatalogEntry, ...]
    access_profile: Optional[MarketDataWorkflowAccessProfile]
    access_decisions: Tuple[MarketDataAccessDecision, ...]
    authorized_entry_ids: Tuple[str, ...]
    denied_entry_ids: Tuple[str, ...]
    served_assets: Tuple[str, ...]
    factor_library: Optional[FactorLibraryAsset]
    yield_curve_version: Optional[YieldCurvePanelVersion]
    factor_exposure_report: Optional[FactorExposureReport]
    factor_library_exposure_bundle: Optional[FactorLibraryExposureBundleAsset]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        payload = _dataclass_to_dict(self)
        if self.factor_library_exposure_bundle is None:
            payload.pop("factor_library_exposure_bundle", None)
        return payload


@dataclass(frozen=True)
class MarketDataWorkflowSessionBundleArchive:
    asset_id: str
    asset_path: str
    anchor_date: str
    public_workflows: Tuple[str, ...]
    covered_workflows: Tuple[str, ...]
    uncovered_workflows: Tuple[str, ...]
    coverage_ratio: float
    bundle_count: int
    workflow_ids: Tuple[str, ...]
    role_ids: Tuple[str, ...]
    effective_session_dates: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    served_assets: Tuple[str, ...]
    authorized_entry_count: int
    denied_entry_count: int
    bundles: Tuple[MarketDataWorkflowSessionAssetBundle, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFormatContract:
    format_id: str
    display_name: str
    commitment: MarketDataCommitmentLevel
    formal_path_kind: str
    supported_data_kinds: Tuple[str, ...]
    metadata_requirements: Tuple[str, ...]
    workspace_consumers: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataPerformanceProfile:
    profile_id: str
    display_name: str
    workflow_id: str
    accelerator_path: str
    fallback_path: str
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_asset: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCapabilityCommitment:
    capability_id: str
    display_name: str
    commitment: MarketDataCommitmentLevel
    stage: MarketDataStage
    workflow_lanes: Tuple[str, ...]
    formal_objects: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    promotion_target: MarketDataStage

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataCoordinationContract:
    contract_id: str
    counterpart: str
    relation_kind: str
    scope: str
    frozen_decision: str
    shared_assets: Tuple[str, ...]
    frozen_stage: MarketDataStage
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFormalAssetReturnPath:
    asset_id: str
    return_target: str
    source_workflows: Tuple[str, ...]
    required_stage: MarketDataStage
    archived_formats: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def serves_workflow(self, workflow_id: str) -> bool:
        if not workflow_id:
            return False
        workflow_token = _normalize_market_data_token(workflow_id)
        return any(
            _normalize_market_data_token(candidate_workflow_id) == workflow_token
            for candidate_workflow_id in self.source_workflows
        )

    def archives_format(self, format_name: str) -> bool:
        if not format_name:
            return False
        format_token = _normalize_market_data_token(format_name)
        return any(
            _normalize_market_data_token(candidate_format) == format_token
            for candidate_format in self.archived_formats
        )

    def targets_object(self, return_target: str) -> bool:
        if not return_target:
            return False
        return _normalize_market_data_token(self.return_target) == _normalize_market_data_token(
            return_target
        )


@dataclass(frozen=True)
class MarketDataDirectoryRefreshBundle:
    asset_id: str
    asset_path: str
    return_path: MarketDataFormalAssetReturnPath
    market_data_catalog: MarketDataCatalogAsset
    directory_archive_manifest: MarketDataDirectoryArchiveManifest
    dataset_access_registry: DatasetAccessGrantRegistry
    refreshed_entry_ids: Tuple[str, ...]
    covered_workflows: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def refreshed_entries_for_workflow(self, workflow_id: str) -> Tuple[MarketDataCatalogEntry, ...]:
        workflow_entry_ids = {
            entry.entry_id for entry in hala_finance_market_data_catalog_entries_for_workflow(workflow_id)
        }
        if not workflow_entry_ids:
            return ()
        refreshed_entry_ids = set(self.refreshed_entry_ids)
        return tuple(
            entry
            for entry in self.market_data_catalog.entries
            if entry.entry_id in workflow_entry_ids and entry.entry_id in refreshed_entry_ids
        )

    def return_paths_for_workflow(self, workflow_id: str) -> Tuple[MarketDataFormalAssetReturnPath, ...]:
        return hala_finance_market_data_formal_asset_return_paths_for_workflow(workflow_id)


@dataclass(frozen=True)
class YieldCurvePanelTraceBundle:
    asset_id: str
    asset_path: str
    return_path: MarketDataFormalAssetReturnPath
    yield_curve_panel_warehouse: YieldCurvePanelWarehouse
    diagnostics_summary: YieldCurvePanelDiagnosticsSummary
    latest_version: YieldCurvePanelVersion
    diagnostic_status_counts: Mapping[str, int]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorLibraryTraceBundle:
    asset_id: str
    asset_path: str
    return_path: MarketDataFormalAssetReturnPath
    factor_library: FactorLibraryAsset
    factor_ids: Tuple[str, ...]
    methodology_assets: Tuple[str, ...]
    metadata_assets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FactorExposureReportTraceBundle:
    asset_id: str
    asset_path: str
    return_path: MarketDataFormalAssetReturnPath
    factor_exposure_report: FactorExposureReport
    factor_exposure_report_summary: FactorExposureReportSummary
    watch_factor_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataPromotionRule:
    lane_id: str
    display_name: str
    current_commitment: MarketDataCommitmentLevel
    target_commitment: MarketDataCommitmentLevel
    stage_target: MarketDataStage
    required_acceptance_case: str
    required_gate: str
    exit_condition: str
    diagnostics_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataPromotionStatus:
    lane_id: str
    current_stage: MarketDataStage
    target_stage: MarketDataStage
    ready_in_current_stage: bool
    blocking_acceptance_case: str
    blocking_gate: str
    next_action: str
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFreezeReadinessReport:
    report_id: str
    asset_path: str
    packet: str
    current_stage: MarketDataStage
    promotion_target: MarketDataStage
    status: str
    freeze_ready: bool
    promotion_ready: bool
    public_capability_count: int
    internal_validation_capability_count: int
    formal_object_count: int
    workflow_count: int
    stage_deliverable_count: int
    acceptance_case_count: int
    public_sample_count: int
    format_contract_count: int
    performance_profile_count: int
    integration_target_count: int
    formal_asset_return_path_count: int
    shared_reclaim_point_count: int
    public_capability_coverage_ratio: float
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    stage_deliverable_coverage_ratio: float
    acceptance_case_coverage_ratio: float
    public_sample_coverage_ratio: float
    format_contract_coverage_ratio: float
    performance_profile_coverage_ratio: float
    integration_target_coverage_ratio: float
    formal_asset_return_path_coverage_ratio: float
    shared_reclaim_point_coverage_ratio: float
    calendar_service_coverage_ratio: float
    promotion_lane_readiness_ratio: float
    promotion_blocker_count: int
    gate_statuses: Mapping[str, bool]
    blocking_items: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFirstUsableReadinessReport:
    report_id: str
    asset_path: str
    packet: str
    current_stage: MarketDataStage
    target_stage: MarketDataStage
    status: str
    ready: bool
    foundation_ready: bool
    public_capability_count: int
    internal_validation_capability_count: int
    workflow_count: int
    integration_target_count: int
    first_usable_promotion_lane_count: int
    ready_first_usable_promotion_lane_count: int
    pending_first_usable_promotion_lane_ids: Tuple[str, ...]
    first_usable_bridge_plan_ids: Tuple[str, ...]
    blocking_items: Tuple[str, ...]
    diagnostic_code: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataGovernanceFreezeAsset:
    asset_id: str
    display_name: str
    asset_path: str
    current_stage: MarketDataStage
    promotion_target: MarketDataStage
    public_mainline_capabilities: Tuple[MarketDataCapabilityCommitment, ...]
    internal_validation_capabilities: Tuple[MarketDataCapabilityCommitment, ...]
    workflow_contracts: Tuple[MarketDataWorkflowContract, ...]
    coordination_contracts: Tuple[MarketDataCoordinationContract, ...]
    promotion_rules: Tuple[MarketDataPromotionRule, ...]
    promotion_statuses: Tuple[MarketDataPromotionStatus, ...]
    formal_asset_return_paths: Tuple[MarketDataFormalAssetReturnPath, ...]
    shared_reclaim_points: Tuple[MarketDataFoundationReclaimPoint, ...]
    bridge_plans: Tuple[MarketDataBridgePlan, ...]
    public_mainline_capability_ids: Tuple[str, ...]
    internal_validation_capability_ids: Tuple[str, ...]
    promotion_ready_lane_ids: Tuple[str, ...]
    pending_promotion_lane_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
    version_tag: str = HALA_FINANCE_MARKET_DATA_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class MarketDataFoundationPacket:
    packet: str
    stage: MarketDataStage
    schema_version: int
    version_tag: str
    market_data_directory_asset_path: str
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    format_contracts: Tuple[MarketDataFormatContract, ...]
    performance_profiles: Tuple[MarketDataPerformanceProfile, ...]
    capability_commitments: Tuple[MarketDataCapabilityCommitment, ...]
    coordination_contracts: Tuple[MarketDataCoordinationContract, ...]
    reclaim_points: Tuple[MarketDataFoundationReclaimPoint, ...]
    stage_deliverables: Tuple[MarketDataStageDeliverable, ...]
    workflow_bindings: Tuple[MarketDataWorkflowBinding, ...]
    formal_objects: Tuple[MarketDataFormalObject, ...]
    workflows: Tuple[MarketDataWorkflowContract, ...]
    acceptance_suite: MarketDataAcceptanceSuite
    template_assets: Tuple[MarketDataTemplateAsset, ...]
    bridge_plans: Tuple[MarketDataBridgePlan, ...]
    formal_asset_return_paths: Tuple[MarketDataFormalAssetReturnPath, ...]
    promotion_rules: Tuple[MarketDataPromotionRule, ...]
    promotion_statuses: Tuple[MarketDataPromotionStatus, ...]
    delivery_coverage: MarketDataDeliveryCoverage
    freeze_readiness_report: MarketDataFreezeReadinessReport
    market_data_catalog: MarketDataCatalogAsset
    directory_archive_manifest: MarketDataDirectoryArchiveManifest
    dataset_access_registry: DatasetAccessGrantRegistry
    market_data_access_strategy_registry: MarketDataAccessStrategyRegistry
    trading_calendar_service: TradingCalendarService
    trading_calendar_service_coverage: TradingCalendarServiceCoverage
    trading_calendar_schedule_feedback_bundle: TradingCalendarScheduleFeedbackBundle
    trading_calendar_schedule_examples: Tuple[TradingCalendarWorkflowSchedule, ...]
    yield_curve_panel_warehouse: YieldCurvePanelWarehouse
    yield_curve_panel_summary: YieldCurvePanelDiagnosticsSummary
    factor_library: FactorLibraryAsset
    factor_exposure_report: FactorExposureReport
    factor_exposure_report_summary: FactorExposureReportSummary
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def _market_data_acceptance_threshold_key(gate: Mapping[str, Any]) -> str:
    unit = str(gate["unit"])
    if unit == "bp":
        return f'{gate["metric_id"]}_{unit}'
    return str(gate["metric_id"])


def _market_data_acceptance_thresholds(acceptance_suite: Mapping[str, Any]) -> Dict[str, Dict[str, float]]:
    thresholds: Dict[str, Dict[str, float]] = {}
    for gate in acceptance_suite["gates"]:
        dimension = str(gate["dimension"])
        thresholds.setdefault(dimension, {})[_market_data_acceptance_threshold_key(gate)] = float(gate["threshold"])
    return thresholds


def _market_data_workflows_served(
    workflows: Tuple[MarketDataWorkflowContract, ...],
) -> list[Dict[str, Any]]:
    return [
        {
            "id": workflow.workflow_id,
            "status": "public"
            if workflow.commitment == MarketDataCommitmentLevel.PUBLIC_MAINLINE
            else "internal_validation",
            "workspace_target": _MARKET_DATA_WORKFLOW_EXECUTION_TARGETS.get(workflow.workflow_id),
            "entrypoints": list(workflow.required_objects),
            "outputs": list(workflow.outputs),
        }
        for workflow in workflows
    ]


def hala_finance_market_data_foundation_snapshot() -> Dict[str, Any]:
    packet = hala_finance_market_data_foundation_packet()
    packet_dict = packet.to_dict()
    acceptance_suite = packet_dict["acceptance_suite"]
    acceptance_gates = [_plain_value(gate) for gate in hala_finance_market_data_acceptance_gates()]
    bridge_plans = packet_dict["bridge_plans"]
    formal_object_records = packet_dict["formal_objects"]
    market_data_catalog = packet_dict["market_data_catalog"]
    dataset_access_registry = packet_dict["dataset_access_registry"]
    market_data_access_strategy_registry = packet_dict["market_data_access_strategy_registry"]
    trading_calendar_service = packet_dict["trading_calendar_service"]
    corporate_action_benchmark = hala_finance_market_data_corporate_action_adjusted_sample()
    volatility_surface_benchmark = hala_finance_market_data_volatility_surface_interpolation_sample()
    yield_curve_fitting_benchmark = hala_finance_market_data_yield_curve_fitting_bridge_sample()
    monte_carlo_benchmark = hala_finance_market_data_monte_carlo_pricing_sample()

    snapshot = {
        "packet": packet_dict["packet"],
        "stage": packet_dict["stage"],
        "schema_version": packet_dict["schema_version"],
        "version_tag": packet_dict["version_tag"],
        "market_data_directory_asset_path": packet_dict["market_data_directory_asset_path"],
        "public_capabilities": packet_dict["public_capabilities"],
        "internal_validation_capabilities": packet_dict["internal_validation_capabilities"],
        "runtime_alignment": packet_dict["runtime_alignment"],
        "integration_targets": packet_dict["integration_targets"],
        "reference_profiles": packet_dict["reference_profiles"],
        "shared_foundation_alignment": packet_dict["shared_foundation_alignment"],
        "reclaim_points": packet_dict["reclaim_points"],
        "format_contracts": packet_dict["format_contracts"],
        "performance_profiles": packet_dict["performance_profiles"],
        "capability_commitments": packet_dict["capability_commitments"],
        "coordination_contracts": packet_dict["coordination_contracts"],
        "workflow_bindings": packet_dict["workflow_bindings"],
        "formal_object_records": formal_object_records,
        "workflow_contracts": packet_dict["workflows"],
        "acceptance_suite": acceptance_suite,
        "acceptance_gates": acceptance_gates,
        "template_asset_records": packet_dict["template_assets"],
        "bridge_plans": bridge_plans,
        "formal_asset_return_paths": packet_dict["formal_asset_return_paths"],
        "promotion_rules": packet_dict["promotion_rules"],
        "promotion_statuses": packet_dict["promotion_statuses"],
        "delivery_coverage": packet_dict["delivery_coverage"],
        "freeze_readiness_report": packet_dict["freeze_readiness_report"],
        "market_data_catalog": market_data_catalog,
        "directory_archive_manifest": packet_dict["directory_archive_manifest"],
        "dataset_access_registry": dataset_access_registry,
        "market_data_access_strategy_registry": market_data_access_strategy_registry,
        "trading_calendar_service": trading_calendar_service,
        "trading_calendar_service_coverage": packet_dict["trading_calendar_service_coverage"],
        "trading_calendar_schedule_feedback_bundle": packet_dict["trading_calendar_schedule_feedback_bundle"],
        "trading_calendar_schedule_examples": packet_dict["trading_calendar_schedule_examples"],
        "yield_curve_panel_warehouse": packet_dict["yield_curve_panel_warehouse"],
        "yield_curve_panel_summary": packet_dict["yield_curve_panel_summary"],
        "yield_curve_fitting_bridge_validation": {
            "quotes": [quote.to_dict() for quote in hala_finance_market_data_yield_curve_fitting_quotes()],
            "queries": [query.to_dict() for query in hala_finance_market_data_yield_curve_fitting_query_sample()],
            "fitted_reference_rows": [
                row.to_dict() for row in hala_finance_market_data_yield_curve_fitted_reference_sample()
            ],
            "fitted_rows": [row.to_dict() for row in yield_curve_fitting_benchmark.fitted_rows],
            "summary": yield_curve_fitting_benchmark.summary.to_dict(),
        },
        "factor_library": packet_dict["factor_library"],
        "factor_exposure_report": packet_dict["factor_exposure_report"],
        "factor_exposure_report_summary": packet_dict["factor_exposure_report_summary"],
        "corporate_action_adjustment_benchmark": {
            "events": [event.to_dict() for event in hala_finance_market_data_corporate_action_events()],
            "raw_rows": [row.to_dict() for row in hala_finance_market_data_corporate_action_price_sample()],
            "adjusted_reference_rows": [
                row.to_dict() for row in hala_finance_market_data_corporate_action_adjusted_reference_sample()
            ],
            "adjusted_rows": [row.to_dict() for row in corporate_action_benchmark.adjusted_rows],
            "summary": corporate_action_benchmark.summary.to_dict(),
        },
        "volatility_surface_interpolation_benchmark": {
            "nodes": [node.to_dict() for node in hala_finance_market_data_volatility_surface_nodes()],
            "queries": [query.to_dict() for query in hala_finance_market_data_volatility_surface_query_sample()],
            "interpolated_reference_rows": [
                row.to_dict() for row in hala_finance_market_data_volatility_surface_interpolated_reference_sample()
            ],
            "interpolated_rows": [row.to_dict() for row in volatility_surface_benchmark.interpolated_rows],
            "summary": volatility_surface_benchmark.summary.to_dict(),
        },
        "monte_carlo_pricing_european_call": {
            "task_ticket": monte_carlo_benchmark.task_ticket.to_dict(),
            "greek_rows": [row.to_dict() for row in monte_carlo_benchmark.greek_rows],
            "warehouse": monte_carlo_benchmark.warehouse.to_dict(),
            "summary": monte_carlo_benchmark.summary.to_dict(),
        },
        "diagnostics": packet_dict["diagnostics"],
        # Compatibility aliases for existing workspace assets.
        "version_semantics": packet_dict["version_tag"],
        "formal_objects": [record["object_id"] for record in formal_object_records],
        "formal_object_types": [
            {
                "object_id": record["object_id"],
                "object_type": record["object_type"],
                "asset_path": record["asset_path"],
                "workspace_target": record["workspace_target"],
            }
            for record in formal_object_records
        ],
        "internal_validation_only_capabilities": packet_dict["internal_validation_capabilities"],
        "workflows_served": _market_data_workflows_served(hala_finance_market_data_workflow_contracts()),
        "shared_foundation_reclaim_points": packet_dict["reclaim_points"],
        "acceptance_thresholds": _market_data_acceptance_thresholds({"gates": acceptance_gates}),
        "catalog_asset": {
            "comparison_keys": market_data_catalog["comparison_keys"],
            "archive_formats": market_data_catalog["archive_formats"],
            "workspace_targets": market_data_catalog["workspace_targets"],
        },
        "catalog_entries": market_data_catalog["entries"],
        "dataset_access_grants": dataset_access_registry["grants"],
        "access_strategy_contracts": market_data_access_strategy_registry["strategies"],
        "trading_calendar_sessions": trading_calendar_service["sessions"],
        "trading_calendar_workflow_schedule_examples": packet_dict["trading_calendar_schedule_examples"],
        "yield_curve_panel_diagnostics_summary": packet_dict["yield_curve_panel_summary"],
        "acceptance_cases": [case["case_id"] for case in acceptance_suite["cases"]],
        "template_assets": [asset["asset_path"] for asset in packet_dict["template_assets"]],
        "external_reference_exit_plans": [
            {
                "reference_project": plan["reference_project"],
                "scope": plan["temporary_scope"],
                "exit_condition": plan["exit_condition"],
            }
            for plan in bridge_plans
        ],
        "asset_paths": [
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            _MARKET_DATA_ACCESS_STRATEGY_REGISTRY_ASSET,
            _MARKET_DATA_FOUNDATION_READINESS_ASSET,
            _MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ASSET,
        ],
    }
    return snapshot


def hala_finance_market_data_foundation_json() -> str:
    return json.dumps(hala_finance_market_data_foundation_snapshot(), ensure_ascii=True, indent=2)


def hala_finance_market_data_foundation_packet_diagnostics() -> Tuple[DiagnosticRecord, ...]:
    return hala_finance_market_data_foundation_packet().diagnostics


def hala_finance_market_data_foundation_packet_diagnostic_find(
    diagnostic_code: str,
) -> Optional[DiagnosticRecord]:
    for diagnostic in hala_finance_market_data_foundation_packet_diagnostics():
        if diagnostic.code == diagnostic_code:
            return diagnostic
    return None


def hala_finance_market_data_public_capabilities() -> Tuple[str, ...]:
    return _MARKET_DATA_PUBLIC_CAPABILITIES


def hala_finance_market_data_internal_validation_capabilities() -> Tuple[str, ...]:
    return _MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES


def hala_finance_market_data_runtime_alignment() -> Tuple[str, ...]:
    return _MARKET_DATA_RUNTIME_ALIGNMENT


def hala_finance_market_data_integration_targets() -> Tuple[str, ...]:
    return _MARKET_DATA_INTEGRATION_TARGETS


def hala_finance_market_data_reference_profiles() -> Tuple[str, ...]:
    return _MARKET_DATA_REFERENCE_PROFILES


def hala_finance_market_data_shared_foundation_alignment() -> Dict[str, str]:
    return dict(_MARKET_DATA_SHARED_FOUNDATION_ALIGNMENT)


def hala_finance_market_data_reclaim_points() -> Tuple[MarketDataFoundationReclaimPoint, ...]:
    return (
        MarketDataFoundationReclaimPoint(
            "runtime_error_model",
            "runtime.error_model",
            "unified runtime errors and diagnostic tags for ingestion, calendar, warehouse, and report objects",
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "yield_curve_panel_warehouse",
                "factor_library",
                "factor_exposure_report",
            ),
            "hala.core.foundation.DiagnosticRecord",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_RUNTIME_READY",
        ),
        MarketDataFoundationReclaimPoint(
            "allocator_object_pool",
            "memory.object_pool",
            "shared caches and staging buffers for market-data payloads and directory snapshots",
            ("market_data_catalog", "yield_curve_panel_warehouse", "factor_library"),
            "shared reusable market-data cache groups",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_ALLOCATOR_READY",
        ),
        MarketDataFoundationReclaimPoint(
            "tensor_sparse_container",
            "array.tensor_sparse_container",
            "columnar assets and sparse diagnostic overlays must stay on the shared container model",
            ("market_data_catalog", "yield_curve_panel_warehouse", "factor_exposure_report"),
            "columnar assets plus sparse diagnostics tags",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_CONTAINER_READY",
        ),
        MarketDataFoundationReclaimPoint(
            "numeric_special_core",
            "numeric.special_function_core",
            "curve and surface math baselines escalate to the shared numeric core instead of topic-private solvers",
            ("yield_curve_panel_warehouse",),
            "self_owned_curve_surface_pipeline",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_NUMERIC_READY",
        ),
        MarketDataFoundationReclaimPoint(
            "optim_autodiff",
            "optim.autodiff",
            "curve fitting and calibration promotion paths escalate into shared optimization and autodiff facilities",
            ("yield_curve_panel_warehouse", "factor_exposure_report"),
            "curve_fitting_and_calibration_escalation",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_OPTIM_READY",
        ),
        MarketDataFoundationReclaimPoint(
            "scheduler_simd_gpu",
            "scheduler.simd_gpu_dispatch",
            "batch, parallel, SIMD, and GPU promotions remain scheduled by the unified runtime policy",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse"),
            "task_scheduler.simd_gpu_policy",
            "HALA_FINANCE_MARKET_DATA_RECLAIM_SCHEDULER_READY",
        ),
    )


def hala_finance_market_data_reclaim_point_find(
    reclaim_id: str,
) -> Optional[MarketDataFoundationReclaimPoint]:
    for reclaim_point in hala_finance_market_data_reclaim_points():
        if reclaim_point.reclaim_id == reclaim_id:
            return reclaim_point
    return None


def hala_finance_market_data_catalog_entries() -> Tuple[MarketDataCatalogEntry, ...]:
    return (
        MarketDataCatalogEntry(
            entry_id="historical_equity_1d_bars_cn_a",
            data_kind="historical_bars",
            provider="self_owned_csv_import",
            permission_scope="research_public",
            formats=("csv", "tsv", "parquet", "arrow"),
            asset_path="market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a",
            latest_version_tag="bars.cn_a.2026q1.v1",
            diagnostic_asset="market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/diagnostics",
            lineage_asset="market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/lineage",
        ),
        MarketDataCatalogEntry(
            entry_id="futures_tick_trades_cffex_if",
            data_kind="tick_trades",
            provider="vendor_snapshot_gateway",
            permission_scope="research_restricted",
            formats=("csv", "parquet", "vendor_snapshot"),
            asset_path="market_data_directory/catalog_asset/futures_tick_trades_cffex_if",
            latest_version_tag="ticks.cffex_if.202603.v1",
            diagnostic_asset="market_data_directory/catalog_asset/futures_tick_trades_cffex_if/diagnostics",
            lineage_asset="market_data_directory/catalog_asset/futures_tick_trades_cffex_if/lineage",
        ),
        MarketDataCatalogEntry(
            entry_id="options_l2_order_book_sse50etf",
            data_kind="order_book",
            provider="vendor_snapshot_gateway",
            permission_scope="desk_restricted",
            formats=("parquet", "arrow", "vendor_snapshot"),
            asset_path="market_data_directory/catalog_asset/options_l2_order_book_sse50etf",
            latest_version_tag="orderbook.sse50etf.202603.v1",
            diagnostic_asset="market_data_directory/catalog_asset/options_l2_order_book_sse50etf/diagnostics",
            lineage_asset="market_data_directory/catalog_asset/options_l2_order_book_sse50etf/lineage",
        ),
        MarketDataCatalogEntry(
            entry_id="macro_indicator_monthly_cn_cpi",
            data_kind="macro_indicator",
            provider="self_owned_tsv_import",
            permission_scope="research_public",
            formats=("csv", "tsv", "hdf5"),
            asset_path="market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi",
            latest_version_tag="macro.cn_cpi.2026m02.v1",
            diagnostic_asset="market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/diagnostics",
            lineage_asset="market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/lineage",
        ),
        MarketDataCatalogEntry(
            entry_id="cny_irs_yield_curve_panel",
            data_kind="yield_curve_panel",
            provider="self_owned_curve_builder",
            permission_scope="desk_restricted",
            formats=("parquet", "arrow", "hdf5"),
            asset_path="fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel",
            latest_version_tag="curve.cny_irs.20260320.v3",
            diagnostic_asset="fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/diagnostics",
            lineage_asset="fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/lineage",
        ),
        MarketDataCatalogEntry(
            entry_id="cn_equity_style_factor_pack",
            data_kind="custom_factor",
            provider="self_owned_factor_pipeline",
            permission_scope="research_restricted",
            formats=("csv", "parquet", "arrow", "hdf5"),
            asset_path="factor_research/factor_library/cn_equity_style_factor_pack",
            latest_version_tag="factors.cn_style.20260320.v2",
            diagnostic_asset="factor_research/factor_library/cn_equity_style_factor_pack/diagnostics",
            lineage_asset="factor_research/factor_library/cn_equity_style_factor_pack/lineage",
        ),
    )


def hala_finance_market_data_catalog_asset() -> MarketDataCatalogAsset:
    entries = hala_finance_market_data_catalog_entries()
    return MarketDataCatalogAsset(
        asset_id="market_data_catalog",
        display_name="Market Data Catalog",
        entries=entries,
        comparison_keys=("data_kind", "provider", "permission_scope", "formats", "latest_version_tag"),
        archive_formats=("json", "csv", "parquet"),
        workspace_targets=_MARKET_DATA_INTEGRATION_TARGETS,
        diagnostics=(
            _info(
                "HALA_FINANCE_MARKET_DATA_DIRECTORY_READY",
                "market data catalog is a formal project asset and can be compared and archived",
                entries=len(entries),
            ),
        ),
    )


def hala_finance_market_data_directory_asset() -> MarketDataDirectoryArchiveManifest:
    return hala_finance_market_data_directory_archive_manifest()


def hala_finance_market_data_catalog_asset_json() -> str:
    catalog = hala_finance_market_data_catalog_asset()
    return json.dumps(catalog.to_dict(), ensure_ascii=True, indent=2)


def hala_finance_market_data_directory_archive_manifest() -> MarketDataDirectoryArchiveManifest:
    catalog = hala_finance_market_data_catalog_asset()
    return MarketDataDirectoryArchiveManifest(
        asset_id="market_data_directory",
        asset_path="market_data_directory",
        catalog_asset_path=catalog.asset_path,
        comparison_keys=catalog.comparison_keys,
        archive_formats=catalog.archive_formats,
        workspace_targets=catalog.workspace_targets,
        entry_count=len(catalog.entries),
        diagnostics=(
            _info(
                "HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_READY",
                "market data directory archive manifest is frozen for compare and archive workflows",
                entry_count=len(catalog.entries),
            ),
        ),
    )


def hala_finance_market_data_directory_archive_manifest_json() -> str:
    manifest = hala_finance_market_data_directory_archive_manifest()
    return json.dumps(manifest.to_dict(), ensure_ascii=True, indent=2)


def hala_finance_market_data_asset_snapshots() -> Tuple[MarketDataAssetSnapshot, ...]:
    return (
        MarketDataAssetSnapshot(
            snapshot_id="market_data_catalog",
            asset_path="market_data_directory/catalog_asset",
            source_path="rsrc/hala-finance/assets/market_data_catalog_asset.json",
            json_payload=hala_finance_market_data_catalog_asset_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_directory",
            asset_path="market_data_directory",
            source_path="rsrc/hala-finance/assets/market_data_directory_archive_manifest_asset.json",
            json_payload=hala_finance_market_data_directory_archive_manifest_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_foundation_freeze",
            asset_path=None,
            source_path="rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            json_payload=hala_finance_market_data_foundation_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="dataset_access_grant",
            asset_path="market_data_directory/dataset_access_grant_registry",
            source_path="rsrc/hala-finance/assets/dataset_access_grant_registry_asset.json",
            json_payload=hala_finance_market_data_dataset_access_registry_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_access_strategy",
            asset_path=_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_ASSET,
            source_path="rsrc/hala-finance/assets/market_data_access_strategy_registry_asset.json",
            json_payload=hala_finance_market_data_access_strategy_registry_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_foundation_readiness",
            asset_path=_MARKET_DATA_FOUNDATION_READINESS_ASSET,
            source_path="rsrc/hala-finance/assets/market_data_foundation_readiness.json",
            json_payload=hala_finance_market_data_freeze_readiness_report_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_first_usable_readiness",
            asset_path=_MARKET_DATA_FIRST_USABLE_READINESS_ASSET,
            source_path="rsrc/hala-finance/assets/market_data_first_usable_readiness.json",
            json_payload=hala_finance_market_data_first_usable_readiness_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_governance_freeze",
            asset_path=_MARKET_DATA_GOVERNANCE_FREEZE_ASSET,
            source_path="rsrc/hala-finance/assets/market_data_governance_freeze_asset.json",
            json_payload=hala_finance_market_data_governance_freeze_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="market_data_directory_refresh_bundle",
            asset_path=_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_ASSET,
            source_path="rsrc/hala-finance/assets/market_data_directory_refresh_bundle_asset.json",
            json_payload=hala_finance_market_data_directory_refresh_bundle_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="trading_calendar_schedule_feedback_bundle",
            asset_path=_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ASSET,
            source_path="rsrc/hala-finance/assets/trading_calendar_schedule_feedback_bundle.json",
            json_payload=hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json(
                _MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ANCHOR_DATE
            ),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="workflow_session_bundle_archive",
            asset_path=_MARKET_DATA_WORKFLOW_SESSION_BUNDLE_ARCHIVE_ASSET,
            source_path="rsrc/hala-finance/assets/workflow_session_bundle_archive_asset.json",
            json_payload=hala_finance_market_data_workflow_session_bundle_archive_json(
                _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE
            ),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="yield_curve_panel_trace_bundle",
            asset_path=_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_ASSET,
            source_path="rsrc/hala-finance/assets/yield_curve_panel_trace_bundle_asset.json",
            json_payload=hala_finance_market_data_yield_curve_panel_trace_bundle_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="factor_library_trace_bundle",
            asset_path=_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_ASSET,
            source_path="rsrc/hala-finance/assets/factor_library_trace_bundle_asset.json",
            json_payload=hala_finance_market_data_factor_library_trace_bundle_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="factor_exposure_report_trace_bundle",
            asset_path=_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_ASSET,
            source_path="rsrc/hala-finance/assets/factor_exposure_report_trace_bundle_asset.json",
            json_payload=hala_finance_market_data_factor_exposure_report_trace_bundle_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="option_research_us_equity_surface",
            asset_path=_MARKET_DATA_OPTION_PUBLIC_SAMPLE_ASSET,
            source_path="rsrc/hala-finance/assets/option_research_us_equity_surface_asset.json",
            json_payload=_market_data_option_research_public_sample_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="fixed_income_cny_curve_pack",
            asset_path=_MARKET_DATA_FIXED_INCOME_PUBLIC_SAMPLE_ASSET,
            source_path="rsrc/hala-finance/assets/fixed_income_cny_curve_pack_asset.json",
            json_payload=_market_data_fixed_income_public_sample_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="permissioned_tick_to_feature_pipeline",
            asset_path=_MARKET_DATA_PERMISSIONED_PIPELINE_PUBLIC_SAMPLE_ASSET,
            source_path="rsrc/hala-finance/assets/permissioned_tick_to_feature_pipeline_asset.json",
            json_payload=_market_data_permissioned_pipeline_public_sample_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="corporate_action_adjustment_benchmark",
            asset_path="internal_samples/corporate_action_adjustment_benchmark",
            source_path="rsrc/hala-finance/assets/corporate_action_adjustment_benchmark_asset.json",
            json_payload=hala_finance_market_data_corporate_action_adjustment_benchmark_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="volatility_surface_interpolation_benchmark",
            asset_path="internal_samples/volatility_surface_interpolation_benchmark",
            source_path="rsrc/hala-finance/assets/volatility_surface_interpolation_benchmark_asset.json",
            json_payload=hala_finance_market_data_volatility_surface_interpolation_benchmark_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="yield_curve_panel_warehouse",
            asset_path="fixed_income/yield_curve_panel_warehouse",
            source_path="rsrc/hala-finance/assets/yield_curve_panel_warehouse_asset.json",
            json_payload=hala_finance_market_data_yield_curve_panel_warehouse_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="yield_curve_fitting_bridge_validation",
            asset_path="internal_samples/yield_curve_fitting_bridge_validation",
            source_path="rsrc/hala-finance/assets/yield_curve_fitting_bridge_validation_asset.json",
            json_payload=hala_finance_market_data_yield_curve_fitting_bridge_validation_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="factor_library",
            asset_path="factor_research/factor_library",
            source_path="rsrc/hala-finance/assets/factor_library_asset.json",
            json_payload=hala_finance_market_data_factor_library_asset_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="factor_exposure_report",
            asset_path="factor_research/exposure_reports/latest",
            source_path="rsrc/hala-finance/assets/factor_exposure_report_asset.json",
            json_payload=hala_finance_market_data_factor_exposure_report_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="factor_library_exposure_bundle",
            asset_path="templates/factor_library_exposure_bundle",
            source_path="rsrc/hala-finance/assets/factor_library_exposure_bundle_asset.json",
            json_payload=hala_finance_market_data_factor_library_exposure_bundle_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="monte_carlo_pricing_benchmark",
            asset_path="internal_samples/monte_carlo_pricing_european_call",
            source_path="rsrc/hala-finance/assets/monte_carlo_pricing_benchmark_asset.json",
            json_payload=hala_finance_market_data_monte_carlo_pricing_benchmark_json(),
        ),
        MarketDataAssetSnapshot(
            snapshot_id="greeks_result_warehouse",
            asset_path="pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm",
            source_path="rsrc/hala-finance/assets/greeks_result_warehouse_asset.json",
            json_payload=hala_finance_market_data_greeks_result_warehouse_json(),
        ),
    )


def hala_finance_market_data_asset_snapshot_find(
    snapshot_id: str,
) -> Optional[MarketDataAssetSnapshot]:
    normalized = _normalize_market_data_token(snapshot_id)
    for snapshot in hala_finance_market_data_asset_snapshots():
        if _normalize_market_data_token(snapshot.snapshot_id) == normalized:
            return snapshot
    return None


def hala_finance_market_data_asset_snapshot_by_path(
    asset_path: str,
) -> Optional[MarketDataAssetSnapshot]:
    normalized = _normalize_market_data_token(asset_path)
    for snapshot in hala_finance_market_data_asset_snapshots():
        if snapshot.asset_path and _normalize_market_data_token(snapshot.asset_path) == normalized:
            return snapshot
    return None


def hala_finance_market_data_asset_snapshot_by_source_path(
    source_path: str,
) -> Optional[MarketDataAssetSnapshot]:
    normalized = _normalize_market_data_token(source_path)
    for snapshot in hala_finance_market_data_asset_snapshots():
        if _normalize_market_data_token(snapshot.source_path) == normalized:
            return snapshot
    return None


def _market_data_asset_snapshot_resolve(
    identifier: str | Path,
) -> Optional[MarketDataAssetSnapshot]:
    normalized = _normalize_market_data_token(str(identifier))
    if not normalized:
        return None
    for snapshot in hala_finance_market_data_asset_snapshots():
        if _normalize_market_data_token(snapshot.snapshot_id) == normalized:
            return snapshot
        if snapshot.asset_path and _normalize_market_data_token(snapshot.asset_path) == normalized:
            return snapshot
        if _normalize_market_data_token(snapshot.source_path) == normalized:
            return snapshot
    return None


def _market_data_asset_source_path(source_path: str) -> Path:
    return hala_resolve_path(__file__, source_path.replace("\\", "/"))


def hala_finance_market_data_asset_document(
    identifier: str | Path,
) -> Optional[Dict[str, Any]]:
    snapshot = _market_data_asset_snapshot_resolve(identifier)
    if snapshot is None:
        return None
    return json.loads(snapshot.json_payload)


def hala_finance_market_data_asset_document_read(identifier: str | Path) -> str:
    snapshot = _market_data_asset_snapshot_resolve(identifier)
    if snapshot is None:
        raise KeyError(f"unknown market-data asset document: {identifier}")
    return _market_data_asset_source_path(snapshot.source_path).read_text(encoding="utf-8")


def hala_finance_market_data_asset_sync_status(
    identifier: str | Path,
) -> Optional[MarketDataAssetSyncStatus]:
    snapshot = _market_data_asset_snapshot_resolve(identifier)
    if snapshot is None:
        return None

    source_path = _market_data_asset_source_path(snapshot.source_path)
    if not source_path.exists():
        return MarketDataAssetSyncStatus(
            snapshot_id=snapshot.snapshot_id,
            asset_path=snapshot.asset_path,
            source_path=snapshot.source_path,
            exists=False,
            in_sync=False,
            drift_fields=("missing",),
            diagnostic_code="HALA_FINANCE_MARKET_DATA_ASSET_MISSING",
        )

    try:
        source_document = json.loads(source_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError:
        return MarketDataAssetSyncStatus(
            snapshot_id=snapshot.snapshot_id,
            asset_path=snapshot.asset_path,
            source_path=snapshot.source_path,
            exists=True,
            in_sync=False,
            drift_fields=("json_invalid",),
            diagnostic_code="HALA_FINANCE_MARKET_DATA_ASSET_SYNC_DRIFT",
        )

    generated_document = json.loads(snapshot.json_payload)
    drift_fields = () if source_document == generated_document else ("document",)
    return MarketDataAssetSyncStatus(
        snapshot_id=snapshot.snapshot_id,
        asset_path=snapshot.asset_path,
        source_path=snapshot.source_path,
        exists=True,
        in_sync=not drift_fields,
        drift_fields=drift_fields,
        diagnostic_code=(
            "HALA_FINANCE_MARKET_DATA_ASSET_SYNC_READY"
            if not drift_fields
            else "HALA_FINANCE_MARKET_DATA_ASSET_SYNC_DRIFT"
        ),
    )


def hala_finance_market_data_foundation_asset_validation() -> MarketDataFoundationAssetValidation:
    snapshot = _market_data_asset_snapshot_resolve("market_data_foundation_freeze")
    if snapshot is None:
        raise KeyError("missing market-data foundation freeze snapshot")

    source_path = _market_data_asset_source_path(snapshot.source_path)
    if not source_path.exists():
        return MarketDataFoundationAssetValidation(
            snapshot_id=snapshot.snapshot_id,
            source_path=snapshot.source_path,
            exists=False,
            valid_json=False,
            packet_matches=False,
            stage_matches=False,
            schema_version_matches=False,
            version_tag_matches=False,
            formal_object_ids_match=False,
            formal_object_asset_paths_match=False,
            validated_formal_object_ids=(),
            missing_formal_object_ids=_MARKET_DATA_FOUNDATION_EXPECTED_FORMAL_OBJECTS,
            drift_fields=("missing",),
            diagnostic_code="HALA_FINANCE_MARKET_DATA_FOUNDATION_ASSET_MISSING",
        )

    try:
        source_document = json.loads(source_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError:
        return MarketDataFoundationAssetValidation(
            snapshot_id=snapshot.snapshot_id,
            source_path=snapshot.source_path,
            exists=True,
            valid_json=False,
            packet_matches=False,
            stage_matches=False,
            schema_version_matches=False,
            version_tag_matches=False,
            formal_object_ids_match=False,
            formal_object_asset_paths_match=False,
            validated_formal_object_ids=(),
            missing_formal_object_ids=_MARKET_DATA_FOUNDATION_EXPECTED_FORMAL_OBJECTS,
            drift_fields=("json_invalid",),
            diagnostic_code="HALA_FINANCE_MARKET_DATA_FOUNDATION_ASSET_INVALID_JSON",
        )

    generated_document = json.loads(snapshot.json_payload)
    packet_matches = source_document.get("packet") == generated_document.get("packet")
    stage_matches = source_document.get("stage") == generated_document.get("stage")
    schema_version_matches = source_document.get("schema_version") == generated_document.get("schema_version")
    version_tag_matches = source_document.get("version_tag") == generated_document.get("version_tag")

    source_formal_object_ids = tuple(source_document.get("formal_objects", ()))
    generated_formal_object_ids = tuple(generated_document.get("formal_objects", ()))
    formal_object_ids_match = source_formal_object_ids == generated_formal_object_ids

    validated_formal_object_ids: list[str] = []
    missing_formal_object_ids: list[str] = []
    source_formal_object_asset_paths: list[tuple[str, Optional[str]]] = []
    generated_formal_object_asset_paths: list[tuple[str, Optional[str]]] = []
    for object_id, document_key in _MARKET_DATA_FOUNDATION_FORMAL_OBJECT_BINDINGS:
        source_record = source_document.get(document_key)
        generated_record = generated_document.get(document_key)
        source_asset_path = (
            source_record.get("asset_path") if isinstance(source_record, dict) else None
        )
        generated_asset_path = (
            generated_record.get("asset_path") if isinstance(generated_record, dict) else None
        )
        source_formal_object_asset_paths.append((object_id, source_asset_path))
        generated_formal_object_asset_paths.append((object_id, generated_asset_path))
        if source_asset_path is None:
            missing_formal_object_ids.append(object_id)
            continue
        validated_formal_object_ids.append(object_id)
    formal_object_asset_paths_match = (
        tuple(source_formal_object_asset_paths) == tuple(generated_formal_object_asset_paths)
        and not missing_formal_object_ids
    )

    drift_fields = []
    if not packet_matches:
        drift_fields.append("packet")
    if not stage_matches:
        drift_fields.append("stage")
    if not schema_version_matches:
        drift_fields.append("schema_version")
    if not version_tag_matches:
        drift_fields.append("version_tag")
    if not formal_object_ids_match:
        drift_fields.append("formal_objects")
    if not formal_object_asset_paths_match:
        drift_fields.append("formal_object_asset_paths")

    return MarketDataFoundationAssetValidation(
        snapshot_id=snapshot.snapshot_id,
        source_path=snapshot.source_path,
        exists=True,
        valid_json=True,
        packet_matches=packet_matches,
        stage_matches=stage_matches,
        schema_version_matches=schema_version_matches,
        version_tag_matches=version_tag_matches,
        formal_object_ids_match=formal_object_ids_match,
        formal_object_asset_paths_match=formal_object_asset_paths_match,
        validated_formal_object_ids=tuple(validated_formal_object_ids),
        missing_formal_object_ids=tuple(missing_formal_object_ids),
        drift_fields=tuple(drift_fields),
        diagnostic_code=(
            "HALA_FINANCE_MARKET_DATA_FOUNDATION_ASSET_VALIDATION_READY"
            if not drift_fields
            else "HALA_FINANCE_MARKET_DATA_FOUNDATION_ASSET_VALIDATION_DRIFT"
        ),
    )


def hala_finance_market_data_foundation_asset_validation_json() -> str:
    return json.dumps(
        hala_finance_market_data_foundation_asset_validation().to_dict(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_catalog_entries_for_format(
    format_name: str,
) -> Tuple[MarketDataCatalogEntry, ...]:
    return hala_finance_market_data_catalog_asset().entries_for_format(format_name)


def hala_finance_market_data_catalog_entries_for_data_kind(
    data_kind: str,
) -> Tuple[MarketDataCatalogEntry, ...]:
    return hala_finance_market_data_catalog_asset().entries_for_data_kind(data_kind)


def hala_finance_market_data_catalog_entries_for_permission(
    permission_scope: str,
) -> Tuple[MarketDataCatalogEntry, ...]:
    return hala_finance_market_data_catalog_asset().entries_for_permission(permission_scope)


def hala_finance_market_data_workflow_entry_ids(workflow_id: str) -> Tuple[str, ...]:
    normalized = _normalize_market_data_token(workflow_id)
    for candidate_workflow_id, entry_ids in _MARKET_DATA_WORKFLOW_ENTRY_COVERAGE.items():
        if _normalize_market_data_token(candidate_workflow_id) == normalized:
            return entry_ids
    return ()


def hala_finance_market_data_catalog_entries_for_workflow(
    workflow_id: str,
) -> Tuple[MarketDataCatalogEntry, ...]:
    explicit_entry_ids = hala_finance_market_data_workflow_entry_ids(workflow_id)
    if explicit_entry_ids:
        entries_by_id = {
            entry.entry_id: entry
            for entry in hala_finance_market_data_catalog_entries()
        }
        return tuple(
            entries_by_id[entry_id]
            for entry_id in explicit_entry_ids
            if entry_id in entries_by_id
        )
    binding = hala_finance_market_data_workflow_binding_for_workflow(workflow_id)
    if binding is None:
        return ()
    return tuple(
        entry
        for entry in hala_finance_market_data_catalog_entries()
        if entry.permission_scope in binding.required_permission_scopes
    )


def hala_finance_market_data_catalog_compare(
    left_entry_id: str,
    right_entry_id: str,
) -> Optional[MarketDataCatalogComparison]:
    return hala_finance_market_data_catalog_asset().compare_entries(left_entry_id, right_entry_id)


def hala_finance_market_data_catalog_entry_find(entry_id: str) -> Optional[MarketDataCatalogEntry]:
    return hala_finance_market_data_catalog_asset().find_entry(entry_id)


def hala_finance_market_data_formal_object_find(object_id: str) -> Optional[MarketDataFormalObject]:
    for formal_object in hala_finance_market_data_formal_objects():
        if formal_object.object_id == object_id:
            return formal_object
    return None


def hala_finance_market_data_workflow_contract_find(workflow_id: str) -> Optional[MarketDataWorkflowContract]:
    normalized = _normalize_market_data_token(workflow_id)
    for workflow in hala_finance_market_data_workflow_contracts():
        if _normalize_market_data_token(workflow.workflow_id) == normalized:
            return workflow
    return None


def hala_finance_market_data_workflow_bindings() -> Tuple[MarketDataWorkflowBinding, ...]:
    return (
        MarketDataWorkflowBinding(
            "binding_market_data_access_and_permission_management",
            "market_data_access_and_permission_management",
            "cn_trading_calendar_core",
            "market_data_catalog",
            "dataset_access_grant",
            ("research_public", "research_restricted", "desk_restricted"),
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "market_data_access_strategy",
            ),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
        ),
        MarketDataWorkflowBinding(
            "binding_sequence_cleaning_and_feature_construction",
            "sequence_cleaning_and_feature_construction",
            "cn_trading_calendar_core",
            "market_data_catalog",
            "dataset_access_grant",
            ("research_public", "research_restricted"),
            ("market_data_catalog", "trading_calendar_service", "factor_library", "factor_exposure_report"),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
        ),
        MarketDataWorkflowBinding(
            "binding_pricing_and_calibration_experiments",
            "pricing_and_calibration_experiments",
            "cn_trading_calendar_core",
            "market_data_catalog",
            "dataset_access_grant",
            ("desk_restricted", "research_restricted"),
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse", "factor_exposure_report"),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
        ),
    )


def hala_finance_market_data_workflow_binding_find(binding_id: str) -> Optional[MarketDataWorkflowBinding]:
    for binding in hala_finance_market_data_workflow_bindings():
        if binding.binding_id == binding_id:
            return binding
    return None


def hala_finance_market_data_workflow_binding_for_workflow(
    workflow_id: str,
) -> Optional[MarketDataWorkflowBinding]:
    normalized = _normalize_market_data_token(workflow_id)
    for binding in hala_finance_market_data_workflow_bindings():
        if _normalize_market_data_token(binding.workflow_id) == normalized:
            return binding
    return None


def hala_finance_market_data_workflow_access_profiles() -> Tuple[MarketDataWorkflowAccessProfile, ...]:
    return (
        MarketDataWorkflowAccessProfile(
            "market_data_access_quant_researcher",
            "market_data_access_and_permission_management",
            "quant_researcher",
            (
                MarketDataWorkflowAccessRequest(
                    "historical_equity_1d_bars_cn_a",
                    "research",
                    "csv",
                ),
                MarketDataWorkflowAccessRequest(
                    "macro_indicator_monthly_cn_cpi",
                    "research",
                    "hdf5",
                ),
            ),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY",
        ),
        MarketDataWorkflowAccessProfile(
            "sequence_feature_quant_researcher",
            "sequence_cleaning_and_feature_construction",
            "quant_researcher",
            (
                MarketDataWorkflowAccessRequest(
                    "futures_tick_trades_cffex_if",
                    "feature_engineering",
                    "vendor_snapshot",
                ),
                MarketDataWorkflowAccessRequest(
                    "cn_equity_style_factor_pack",
                    "factor_research",
                    "parquet",
                ),
            ),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY",
        ),
        MarketDataWorkflowAccessProfile(
            "pricing_calibration_engineer",
            "pricing_and_calibration_experiments",
            "financial_engineering_algorithm_engineer",
            (
                MarketDataWorkflowAccessRequest(
                    "options_l2_order_book_sse50etf",
                    "pricing_research",
                    "vendor_snapshot",
                ),
                MarketDataWorkflowAccessRequest(
                    "cny_irs_yield_curve_panel",
                    "curve_calibration",
                    "hdf5",
                ),
            ),
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY",
        ),
    )


def hala_finance_market_data_workflow_access_profile_find(
    workflow_id: str,
    role_id: str,
) -> Optional[MarketDataWorkflowAccessProfile]:
    normalized_workflow = _normalize_market_data_token(workflow_id)
    normalized_role = _normalize_market_data_token(role_id)
    for profile in hala_finance_market_data_workflow_access_profiles():
        if (
            _normalize_market_data_token(profile.workflow_id) == normalized_workflow
            and _normalize_market_data_token(profile.role_id) == normalized_role
        ):
            return profile
    return None


def hala_finance_market_data_access_strategy_contracts() -> Tuple[MarketDataAccessStrategyContract, ...]:
    bindings_by_workflow = {
        binding.workflow_id: binding for binding in hala_finance_market_data_workflow_bindings()
    }
    workflows_by_id = {
        workflow.workflow_id: workflow for workflow in hala_finance_market_data_workflow_contracts()
    }
    contracts = []
    for profile in hala_finance_market_data_workflow_access_profiles():
        binding = bindings_by_workflow.get(profile.workflow_id)
        workflow = workflows_by_id.get(profile.workflow_id)
        if binding is None or workflow is None:
            continue
        requested_formats = tuple(request.requested_format for request in profile.requests)
        format_contract_ids = []
        for request in profile.requests:
            catalog_entry = hala_finance_market_data_catalog_entry_find(request.entry_id)
            format_contract = (
                _market_data_format_contract_for_request(catalog_entry, request.requested_format)
                if catalog_entry is not None
                else None
            )
            if format_contract is not None:
                format_contract_ids.append(format_contract.format_id)
        contracts.append(
            MarketDataAccessStrategyContract(
                strategy_id=(
                    "access_strategy."
                    f"{_normalize_market_data_token(profile.workflow_id)}."
                    f"{_normalize_market_data_token(profile.role_id)}"
                ),
                workflow_id=profile.workflow_id,
                role_id=profile.role_id,
                workflow_binding_id=binding.binding_id,
                access_profile_id=profile.profile_id,
                calendar_id=binding.calendar_id,
                directory_asset_id=binding.directory_asset_id,
                access_registry_id=binding.access_registry_id,
                required_objects=workflow.required_objects,
                workflow_outputs=workflow.outputs,
                required_permission_scopes=binding.required_permission_scopes,
                requested_entry_ids=tuple(request.entry_id for request in profile.requests),
                requested_purposes=tuple(request.purpose for request in profile.requests),
                requested_formats=requested_formats,
                format_contract_ids=tuple(format_contract_ids),
                served_assets=binding.served_assets,
                workspace_target=_MARKET_DATA_WORKFLOW_EXECUTION_TARGETS.get(profile.workflow_id),
                diagnostic_code="HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY",
            )
        )
    return tuple(contracts)


def hala_finance_market_data_access_strategy_contract_find(
    strategy_id: str,
) -> Optional[MarketDataAccessStrategyContract]:
    return hala_finance_market_data_access_strategy_registry().find_contract(strategy_id)


def hala_finance_market_data_access_strategy_contract_for_workflow_role(
    workflow_id: str,
    role_id: str,
) -> Optional[MarketDataAccessStrategyContract]:
    return hala_finance_market_data_access_strategy_registry().for_workflow_role(
        workflow_id,
        role_id,
    )


def hala_finance_market_data_access_strategy_registry() -> MarketDataAccessStrategyRegistry:
    contracts = hala_finance_market_data_access_strategy_contracts()
    workflow_ids = tuple(dict.fromkeys(contract.workflow_id for contract in contracts))
    role_ids = tuple(dict.fromkeys(contract.role_id for contract in contracts))
    calendar_ids = tuple(dict.fromkeys(contract.calendar_id for contract in contracts))
    coverage_ratio = _market_data_coverage_ratio(workflow_ids, _MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS)
    diagnostics = (
        _warning(
            "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_INCOMPLETE",
            "market data access strategy registry is missing one or more frozen workflow strategies",
            strategy_count=len(contracts),
            workflow_count=len(workflow_ids),
            expected_workflow_count=len(_MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS),
            workflow_coverage_ratio=coverage_ratio,
        ),
    )
    if coverage_ratio >= 1.0:
        diagnostics = (
            _info(
                "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_READY",
                "market data access strategy registry freezes workflow, role, permission, and served-asset contracts for every foundation workflow",
                strategy_count=len(contracts),
                workflow_count=len(workflow_ids),
                role_count=len(role_ids),
                workflow_coverage_ratio=coverage_ratio,
            ),
        )
    return MarketDataAccessStrategyRegistry(
        asset_id="market_data_access_strategy",
        strategies=contracts,
        workflow_ids=workflow_ids,
        role_ids=role_ids,
        calendar_ids=calendar_ids,
        access_registry_id="dataset_access_grant",
        workflow_coverage_ratio=coverage_ratio,
        audit_asset="market_data_directory/access_strategy_registry/audit",
        diagnostics=diagnostics,
    )


def hala_finance_market_data_access_strategy_registry_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_access_strategy_registry().to_dict()


def hala_finance_market_data_access_strategy_registry_json() -> str:
    return json.dumps(
        hala_finance_market_data_access_strategy_registry_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_format_contracts() -> Tuple[MarketDataFormatContract, ...]:
    return (
        MarketDataFormatContract(
            "csv_tsv_ingestion_contract",
            "CSV and TSV Formal Intake Contract",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "row_text_interop",
            ("historical_bars", "macro_indicator", "custom_factor"),
            ("delimiter_declared", "encoding_declared", "header_schema_frozen", "frequency_or_timezone_declared"),
            ("desktop_shell.workspace", "project_space"),
            "HALA_FINANCE_MARKET_DATA_FORMAT_CSV_TSV_READY",
        ),
        MarketDataFormatContract(
            "vendor_snapshot_ingestion_contract",
            "Vendor Snapshot Tick And Order Book Contract",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "snapshot_interop",
            ("tick_trades", "order_book"),
            ("vendor_schema_version", "event_timezone", "sequence_integrity", "permission_scope_declared"),
            ("task_scheduler", "project_space"),
            "HALA_FINANCE_MARKET_DATA_FORMAT_VENDOR_SNAPSHOT_READY",
        ),
        MarketDataFormatContract(
            "parquet_arrow_columnar_contract",
            "Parquet and Arrow Columnar Market Data Contract",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "columnar_interop",
            ("historical_bars", "tick_trades", "order_book", "yield_curve_panel", "custom_factor"),
            ("column_units_declared", "logical_types_frozen", "lineage_version_embedded", "nullability_declared"),
            ("desktop_shell.workspace", "unified_report", "unified_database"),
            "HALA_FINANCE_MARKET_DATA_FORMAT_COLUMNAR_READY",
        ),
        MarketDataFormatContract(
            "hdf5_scenario_cache_contract",
            "HDF5 Scenario Cache Metadata Contract",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "scenario_cache_interop",
            ("macro_indicator", "yield_curve_panel", "custom_factor"),
            ("metadata_manifest", "version_tag", "unit_declaration", "encoding_declaration", "precision_declaration"),
            ("project_space", "unified_report", "unified_database"),
            "HALA_FINANCE_MARKET_DATA_FORMAT_HDF5_READY",
        ),
    )


def hala_finance_market_data_format_contract_find(format_id: str) -> Optional[MarketDataFormatContract]:
    for contract in hala_finance_market_data_format_contracts():
        if contract.format_id == format_id:
            return contract
    return None


def _market_data_format_contract_for_request(
    entry: Optional[MarketDataCatalogEntry],
    requested_format: Optional[str],
) -> Optional[MarketDataFormatContract]:
    if entry is None or not requested_format:
        return None

    format_token = _normalize_market_data_token(requested_format)
    if format_token in {"csv", "tsv"}:
        contract_id = "csv_tsv_ingestion_contract"
    elif format_token == "vendor_snapshot":
        contract_id = "vendor_snapshot_ingestion_contract"
    elif format_token in {"parquet", "arrow"}:
        contract_id = "parquet_arrow_columnar_contract"
    elif format_token == "hdf5":
        contract_id = "hdf5_scenario_cache_contract"
    else:
        return None

    contract = hala_finance_market_data_format_contract_find(contract_id)
    if contract is None:
        return None

    data_kind_token = _normalize_market_data_token(entry.data_kind)
    if not any(
        _normalize_market_data_token(data_kind) == data_kind_token
        for data_kind in contract.supported_data_kinds
    ):
        return None
    return contract


def hala_finance_market_data_performance_profiles() -> Tuple[MarketDataPerformanceProfile, ...]:
    return (
        MarketDataPerformanceProfile(
            "throughput_memory_baseline",
            "Tick to Feature Throughput and Memory Baseline",
            "sequence_cleaning_and_feature_construction",
            "scheduler.simd_gpu_dispatch:portable_batch_cpu",
            "scheduler.simd_gpu_dispatch:single_stream_cpu",
            "min_tick_to_feature_rows_per_second",
            ">=",
            250000.0,
            "rows_per_second",
            "performance_profiles/throughput_memory_baseline",
            "HALA_FINANCE_MARKET_DATA_PROFILE_THROUGHPUT_READY",
        ),
        MarketDataPerformanceProfile(
            "volatility_surface_interpolation_benchmark",
            "Volatility Surface Interpolation Benchmark",
            "pricing_and_calibration_experiments",
            "numeric.special_function_core:vectorized_surface_interp",
            "numeric.special_function_core:scalar_surface_interp",
            "max_relative_surface_error",
            "<=",
            1.0e-8,
            "relative_error",
            "internal_samples/volatility_surface_interpolation_benchmark",
            "HALA_FINANCE_MARKET_DATA_PROFILE_SURFACE_READY",
        ),
        MarketDataPerformanceProfile(
            "yield_curve_fitting_bridge_profile",
            "Yield Curve Fitting Bridge Profile",
            "pricing_and_calibration_experiments",
            "optim.autodiff:shared_curve_fit",
            "optim.autodiff:deterministic_cpu_fit",
            "cross_workflow_curve_delta_gap",
            "<=",
            0.5,
            "bp",
            "internal_samples/yield_curve_fitting_bridge_validation",
            "HALA_FINANCE_MARKET_DATA_PROFILE_CURVE_FIT_READY",
        ),
        MarketDataPerformanceProfile(
            "hardware_promotion_policy",
            "Hardware Promotion With Stable Degradation Profile",
            "pricing_and_calibration_experiments",
            "scheduler.simd_gpu_dispatch:avx2_avx512_cuda",
            "scheduler.simd_gpu_dispatch:portable_scalar_cpu",
            "max_fallback_latency_multiplier",
            "<=",
            4.0,
            "latency_multiplier",
            "performance_profiles/hardware_promotion_evaluation",
            "HALA_FINANCE_MARKET_DATA_PROFILE_HARDWARE_READY",
        ),
    )


def hala_finance_market_data_performance_profile_find(
    profile_id: str,
) -> Optional[MarketDataPerformanceProfile]:
    for profile in hala_finance_market_data_performance_profiles():
        if profile.profile_id == profile_id:
            return profile
    return None


def hala_finance_market_data_delivery_coverage() -> MarketDataDeliveryCoverage:
    template_assets = hala_finance_market_data_template_assets()
    acceptance_cases = hala_finance_market_data_acceptance_cases()
    performance_profiles = hala_finance_market_data_performance_profiles()
    return MarketDataDeliveryCoverage(
        function=tuple(object_id.object_id for object_id in hala_finance_market_data_formal_objects()),
        performance=tuple(profile.evidence_asset for profile in performance_profiles),
        diagnostic=(
            "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
            "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
            "HALA_FINANCE_MARKET_DATA_INTERNAL_LANES_NOT_PUBLIC",
        ),
        documentation=(
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            "documentation/market_data_directory_contract",
        ),
        template=tuple(
            asset.asset_path
            for asset in template_assets
            if asset.asset_path.startswith("templates/") or asset.asset_path.startswith("bridge_plans/")
        ),
        public_sample=tuple(case.asset_path for case in acceptance_cases if case.public_sample),
    )


def hala_finance_market_data_capability_commitments() -> Tuple[MarketDataCapabilityCommitment, ...]:
    return (
        MarketDataCapabilityCommitment(
            "unified_ingestion_and_permission_governance",
            "Unified Ingestion And Permission Governance",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FOUNDATION_FROZEN,
            ("market_data_access_and_permission_management",),
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "market_data_access_strategy",
            ),
            ("formal_object_coverage",),
            ("runtime.error_model", "runtime.diagnostic_tags"),
            MarketDataStage.FOUNDATION_FROZEN,
        ),
        MarketDataCapabilityCommitment(
            "market_data_directory_compare_and_archive",
            "Market Data Directory Compare And Archive",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FOUNDATION_FROZEN,
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            ("market_data_catalog",),
            ("formal_object_coverage", "throughput_and_memory_efficiency"),
            ("runtime.error_model", "array.tensor_sparse_container"),
            MarketDataStage.FOUNDATION_FROZEN,
        ),
        MarketDataCapabilityCommitment(
            "trading_calendar_workflow_service",
            "Trading Calendar Workflow Service",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FOUNDATION_FROZEN,
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            ("trading_calendar_service",),
            ("formal_object_coverage", "public_workflow_service_coverage"),
            ("runtime.error_model", "scheduler.simd_gpu_dispatch"),
            MarketDataStage.FOUNDATION_FROZEN,
        ),
        MarketDataCapabilityCommitment(
            "yield_curve_panel_warehouse_traceability",
            "Yield Curve Panel Warehouse Traceability",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FOUNDATION_FROZEN,
            ("pricing_and_calibration_experiments",),
            ("yield_curve_panel_warehouse",),
            ("pricing_correctness_and_numerical_stability", "risk_consistency"),
            ("runtime.error_model", "numeric.special_function_core", "optim.autodiff"),
            MarketDataStage.FOUNDATION_FROZEN,
        ),
        MarketDataCapabilityCommitment(
            "factor_library_and_exposure_report",
            "Factor Library And Exposure Report",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FOUNDATION_FROZEN,
            (
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            ("factor_library", "factor_exposure_report"),
            ("formal_object_coverage", "risk_consistency"),
            ("runtime.error_model", "array.tensor_sparse_container"),
            MarketDataStage.FOUNDATION_FROZEN,
        ),
        MarketDataCapabilityCommitment(
            "missing_value_repair",
            "Missing Value Repair",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataStage.FOUNDATION_FROZEN,
            ("sequence_cleaning_and_feature_construction",),
            ("factor_library", "factor_exposure_report"),
            ("throughput_and_memory_efficiency",),
            ("runtime.error_model", "scheduler.simd_gpu_dispatch"),
            MarketDataStage.FIRST_USABLE,
        ),
        MarketDataCapabilityCommitment(
            "outlier_clipping",
            "Outlier Clipping",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataStage.FOUNDATION_FROZEN,
            ("sequence_cleaning_and_feature_construction",),
            ("factor_library", "factor_exposure_report"),
            ("throughput_and_memory_efficiency",),
            ("runtime.error_model", "scheduler.simd_gpu_dispatch"),
            MarketDataStage.FIRST_USABLE,
        ),
        MarketDataCapabilityCommitment(
            "corporate_action_adjustment",
            "Corporate Action Adjustment",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataStage.FOUNDATION_FROZEN,
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            ("market_data_catalog", "yield_curve_panel_warehouse", "factor_exposure_report"),
            ("risk_consistency",),
            ("runtime.error_model", "runtime.diagnostic_tags"),
            MarketDataStage.CROSS_MODULE,
        ),
        MarketDataCapabilityCommitment(
            "volatility_surface_interpolation",
            "Volatility Surface Interpolation",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataStage.FOUNDATION_FROZEN,
            ("pricing_and_calibration_experiments",),
            ("yield_curve_panel_warehouse",),
            ("pricing_correctness_and_numerical_stability", "throughput_and_memory_efficiency"),
            ("runtime.error_model", "numeric.special_function_core", "scheduler.simd_gpu_dispatch"),
            MarketDataStage.PERFORMANCE_CLOSURE,
        ),
        MarketDataCapabilityCommitment(
            "yield_curve_fitting",
            "Yield Curve Fitting",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataStage.FOUNDATION_FROZEN,
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse"),
            ("pricing_correctness_and_numerical_stability", "risk_consistency"),
            ("runtime.error_model", "optim.autodiff"),
            MarketDataStage.CROSS_MODULE,
        ),
    )


def hala_finance_market_data_capability_commitment_find(
    capability_id: str,
) -> Optional[MarketDataCapabilityCommitment]:
    for commitment in hala_finance_market_data_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


def hala_finance_market_data_coordination_contracts() -> Tuple[MarketDataCoordinationContract, ...]:
    return (
        MarketDataCoordinationContract(
            "access_permission_workflow_contract",
            "market_data_access_and_permission_management",
            "primary_workflow",
            "catalog, calendar, and access registry are the frozen source objects for intake and permission governance",
            "directory asset, calendar schedules, access grants, and access strategies are the only public entrypoints promised in the foundation stage",
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "market_data_access_strategy",
            ),
            MarketDataStage.FOUNDATION_FROZEN,
            "HALA_FINANCE_MARKET_DATA_COORDINATION_ACCESS_READY",
        ),
        MarketDataCoordinationContract(
            "sequence_feature_workflow_contract",
            "sequence_cleaning_and_feature_construction",
            "downstream_workflow",
            "permissioned tick-to-feature and factor workflows consume the frozen catalog and calendar surfaces",
            "factor library and exposure report names are frozen and cannot be renamed during integration",
            ("market_data_catalog", "trading_calendar_service", "factor_library", "factor_exposure_report"),
            MarketDataStage.FOUNDATION_FROZEN,
            "HALA_FINANCE_MARKET_DATA_COORDINATION_FEATURE_READY",
        ),
        MarketDataCoordinationContract(
            "pricing_calibration_workflow_contract",
            "pricing_and_calibration_experiments",
            "downstream_workflow",
            "option research and fixed-income workflows consume the frozen directory, calendar, and panel-warehouse surfaces",
            "yield curve panel warehouse diagnostics and lineage remain traceable across pricing and calibration experiments",
            (
                "market_data_catalog",
                "trading_calendar_service",
                "yield_curve_panel_warehouse",
                "factor_exposure_report",
            ),
            MarketDataStage.FOUNDATION_FROZEN,
            "HALA_FINANCE_MARKET_DATA_COORDINATION_PRICING_READY",
        ),
        MarketDataCoordinationContract(
            "quantlib_reference_contract",
            "QuantLib",
            "external_reference",
            "workflow organization and acceptance sample comparison only",
            "self-owned implementations remain the mainline and the bridge exits once public pricing and calibration samples pass on self-owned code",
            ("yield_curve_panel_warehouse", "option_research_us_equity_surface", "fixed_income_cny_curve_pack"),
            MarketDataStage.FOUNDATION_FROZEN,
            "HALA_FINANCE_MARKET_DATA_COORDINATION_QUANTLIB_READY",
        ),
        MarketDataCoordinationContract(
            "runtime_error_model_contract",
            "runtime.error_model",
            "shared_foundation",
            "ingestion, calendar rolls, panel diagnostics, and factor reports emit the unified diagnostic language",
            "topic-private exception vocabularies and failure categories are not permitted",
            (
                "market_data_catalog",
                "trading_calendar_service",
                "dataset_access_grant",
                "yield_curve_panel_warehouse",
                "factor_library",
                "factor_exposure_report",
            ),
            MarketDataStage.FOUNDATION_FROZEN,
            "HALA_FINANCE_MARKET_DATA_COORDINATION_RUNTIME_READY",
        ),
    )


def hala_finance_market_data_coordination_contract_find(
    contract_id: str,
) -> Optional[MarketDataCoordinationContract]:
    for contract in hala_finance_market_data_coordination_contracts():
        if contract.contract_id == contract_id:
            return contract
    return None


def hala_finance_market_data_formal_asset_return_paths() -> Tuple[MarketDataFormalAssetReturnPath, ...]:
    return (
        MarketDataFormalAssetReturnPath(
            "market_data_directory_refresh_bundle",
            "market_data_catalog",
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            MarketDataStage.FOUNDATION_FROZEN,
            ("json", "csv", "parquet"),
            "HALA_FINANCE_MARKET_DATA_RETURN_DIRECTORY_READY",
        ),
        MarketDataFormalAssetReturnPath(
            "trading_calendar_schedule_feedback_bundle",
            "trading_calendar_service",
            (
                "market_data_access_and_permission_management",
                "sequence_cleaning_and_feature_construction",
                "pricing_and_calibration_experiments",
            ),
            MarketDataStage.FOUNDATION_FROZEN,
            ("json", "csv"),
            "HALA_FINANCE_MARKET_DATA_RETURN_CALENDAR_READY",
        ),
        MarketDataFormalAssetReturnPath(
            "yield_curve_panel_trace_bundle",
            "yield_curve_panel_warehouse",
            ("pricing_and_calibration_experiments",),
            MarketDataStage.FOUNDATION_FROZEN,
            ("parquet", "arrow", "hdf5"),
            "HALA_FINANCE_MARKET_DATA_RETURN_CURVE_PANEL_READY",
        ),
        MarketDataFormalAssetReturnPath(
            "factor_library_trace_bundle",
            "factor_library",
            ("sequence_cleaning_and_feature_construction",),
            MarketDataStage.FOUNDATION_FROZEN,
            ("csv", "parquet", "arrow", "hdf5"),
            "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_LIBRARY_READY",
        ),
        MarketDataFormalAssetReturnPath(
            "factor_exposure_report_trace_bundle",
            "factor_exposure_report",
            ("sequence_cleaning_and_feature_construction", "pricing_and_calibration_experiments"),
            MarketDataStage.FOUNDATION_FROZEN,
            ("json", "csv", "parquet"),
            "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_REPORT_READY",
        ),
    )


def hala_finance_market_data_formal_asset_return_paths_for_workflow(
    workflow_id: str,
) -> Tuple[MarketDataFormalAssetReturnPath, ...]:
    return tuple(
        return_path
        for return_path in hala_finance_market_data_formal_asset_return_paths()
        if return_path.serves_workflow(workflow_id)
    )


def hala_finance_market_data_formal_asset_return_paths_for_format(
    format_name: str,
) -> Tuple[MarketDataFormalAssetReturnPath, ...]:
    return tuple(
        return_path
        for return_path in hala_finance_market_data_formal_asset_return_paths()
        if return_path.archives_format(format_name)
    )


def hala_finance_market_data_formal_asset_return_paths_for_return_target(
    return_target: str,
) -> Tuple[MarketDataFormalAssetReturnPath, ...]:
    return tuple(
        return_path
        for return_path in hala_finance_market_data_formal_asset_return_paths()
        if return_path.targets_object(return_target)
    )


def hala_finance_market_data_formal_asset_return_path_find(
    asset_id: str,
) -> Optional[MarketDataFormalAssetReturnPath]:
    for return_path in hala_finance_market_data_formal_asset_return_paths():
        if return_path.asset_id == asset_id:
            return return_path
    return None


def _market_data_required_formal_asset_return_path(
    asset_id: str,
) -> MarketDataFormalAssetReturnPath:
    return_path = hala_finance_market_data_formal_asset_return_path_find(asset_id)
    if return_path is None:
        raise KeyError(f"unknown formal asset return path: {asset_id}")
    return return_path


def hala_finance_market_data_directory_refresh_bundle_asset() -> MarketDataDirectoryRefreshBundle:
    return_path = _market_data_required_formal_asset_return_path(
        "market_data_directory_refresh_bundle"
    )
    catalog = hala_finance_market_data_catalog_asset()
    manifest = hala_finance_market_data_directory_archive_manifest()
    registry = hala_finance_market_data_dataset_access_registry()
    refreshed_entry_ids = tuple(entry.entry_id for entry in catalog.entries)
    diagnostics = (
        _info(
            "HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_READY",
            "the market data directory refresh bundle freezes catalog, archive manifest, and access grants as a single return asset",
            refreshed_entry_count=len(refreshed_entry_ids),
            workflow_count=len(return_path.source_workflows),
            workspace_target_count=len(manifest.workspace_targets),
        ),
    )
    return MarketDataDirectoryRefreshBundle(
        asset_id=return_path.asset_id,
        asset_path=_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_ASSET,
        return_path=return_path,
        market_data_catalog=catalog,
        directory_archive_manifest=manifest,
        dataset_access_registry=registry,
        refreshed_entry_ids=refreshed_entry_ids,
        covered_workflows=return_path.source_workflows,
        workspace_targets=manifest.workspace_targets,
        diagnostics=diagnostics,
    )


def hala_finance_market_data_directory_refresh_bundle_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_directory_refresh_bundle_asset().to_dict()


def hala_finance_market_data_directory_refresh_bundle_json() -> str:
    return json.dumps(
        hala_finance_market_data_directory_refresh_bundle_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_directory_refresh_bundle_entries_for_workflow(
    workflow_id: str,
) -> Tuple[MarketDataCatalogEntry, ...]:
    return hala_finance_market_data_directory_refresh_bundle_asset().refreshed_entries_for_workflow(
        workflow_id
    )


def hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow(
    workflow_id: str,
) -> Tuple[MarketDataFormalAssetReturnPath, ...]:
    return hala_finance_market_data_directory_refresh_bundle_asset().return_paths_for_workflow(
        workflow_id
    )


def hala_finance_market_data_yield_curve_panel_trace_bundle_asset() -> YieldCurvePanelTraceBundle:
    return_path = _market_data_required_formal_asset_return_path("yield_curve_panel_trace_bundle")
    warehouse = hala_finance_market_data_yield_curve_panel_warehouse()
    diagnostics_summary = hala_finance_market_data_yield_curve_panel_diagnostics_summary()
    latest_version = warehouse.latest_version()
    diagnostic_status_counts = warehouse.diagnostic_status_counts()
    diagnostics = (
        _info(
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_TRACE_BUNDLE_READY",
            "the yield curve panel warehouse now emits a frozen trace bundle with version, diagnostics, and lineage coverage",
            latest_version_id=latest_version.version_id,
            total_version_count=len(warehouse.versions),
            warning_version_count=diagnostics_summary.warning_version_count,
        ),
    )
    return YieldCurvePanelTraceBundle(
        asset_id=return_path.asset_id,
        asset_path=_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_ASSET,
        return_path=return_path,
        yield_curve_panel_warehouse=warehouse,
        diagnostics_summary=diagnostics_summary,
        latest_version=latest_version,
        diagnostic_status_counts=diagnostic_status_counts,
        diagnostics=diagnostics,
    )


def hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_yield_curve_panel_trace_bundle_asset().to_dict()


def hala_finance_market_data_yield_curve_panel_trace_bundle_json() -> str:
    return json.dumps(
        hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_factor_library_trace_bundle_asset() -> FactorLibraryTraceBundle:
    return_path = _market_data_required_formal_asset_return_path("factor_library_trace_bundle")
    factor_library = hala_finance_market_data_factor_library_asset()
    factor_ids = tuple(factor.factor_id for factor in factor_library.factors)
    methodology_assets = tuple(factor.methodology_asset for factor in factor_library.factors)
    metadata_assets = tuple(factor.metadata_asset for factor in factor_library.factors)
    diagnostics = (
        _info(
            "HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_READY",
            "the factor library trace bundle freezes factor metadata and methodology evidence for downstream reuse",
            factor_count=len(factor_ids),
            workflow_count=len(factor_library.supported_workflows),
        ),
    )
    return FactorLibraryTraceBundle(
        asset_id=return_path.asset_id,
        asset_path=_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_ASSET,
        return_path=return_path,
        factor_library=factor_library,
        factor_ids=factor_ids,
        methodology_assets=methodology_assets,
        metadata_assets=metadata_assets,
        diagnostics=diagnostics,
    )


def hala_finance_market_data_factor_library_trace_bundle_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_factor_library_trace_bundle_asset().to_dict()


def hala_finance_market_data_factor_library_trace_bundle_json() -> str:
    return json.dumps(
        hala_finance_market_data_factor_library_trace_bundle_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_factor_exposure_report_trace_bundle_asset() -> FactorExposureReportTraceBundle:
    return_path = _market_data_required_formal_asset_return_path(
        "factor_exposure_report_trace_bundle"
    )
    factor_exposure_report = hala_finance_market_data_exposure_report_sample()
    factor_exposure_report_summary = _factor_exposure_report_summary_from_report(
        factor_exposure_report
    )
    watch_factor_ids = tuple(
        exposure.factor_id for exposure in factor_exposure_report.watch_exposures()
    )
    diagnostics = (
        _info(
            "HALA_FINANCE_MARKET_DATA_FACTOR_REPORT_TRACE_BUNDLE_READY",
            "the factor exposure report trace bundle freezes report diagnostics, lineage, and watch-list exposures",
            report_id=factor_exposure_report.report_id,
            factor_count=factor_exposure_report_summary.factor_count,
            watch_factor_count=len(watch_factor_ids),
        ),
    )
    return FactorExposureReportTraceBundle(
        asset_id=return_path.asset_id,
        asset_path=_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_ASSET,
        return_path=return_path,
        factor_exposure_report=factor_exposure_report,
        factor_exposure_report_summary=factor_exposure_report_summary,
        watch_factor_ids=watch_factor_ids,
        diagnostics=diagnostics,
    )


def hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_factor_exposure_report_trace_bundle_asset().to_dict()


def hala_finance_market_data_factor_exposure_report_trace_bundle_json() -> str:
    return json.dumps(
        hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_acceptance_gate_find(gate_id: str) -> Optional[MarketDataAcceptanceGate]:
    for gate in hala_finance_market_data_acceptance_gates():
        if gate.gate_id == gate_id:
            return gate
    return None


def hala_finance_market_data_template_asset_find(template_id: str) -> Optional[MarketDataTemplateAsset]:
    for template in hala_finance_market_data_template_assets():
        if template.template_id == template_id:
            return template
    return None


def hala_finance_market_data_acceptance_case_find(case_id: str) -> Optional[MarketDataAcceptanceCase]:
    for case in hala_finance_market_data_acceptance_cases():
        if case.case_id == case_id:
            return case
    return None


def hala_finance_market_data_dataset_access_grants() -> Tuple[DatasetAccessGrant, ...]:
    return (
        DatasetAccessGrant(
            grant_id="grant_hist_bars_quant_research",
            entry_id="historical_equity_1d_bars_cn_a",
            role_id="quant_researcher",
            purpose="research",
            permission_scope="research_public",
            workflow_id="market_data_access_and_permission_management",
            valid_from="2026-03-01",
            valid_until="2026-12-31",
            workspace_target="desktop_shell.workspace",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/lineage",
        ),
        DatasetAccessGrant(
            grant_id="grant_macro_quant_research",
            entry_id="macro_indicator_monthly_cn_cpi",
            role_id="quant_researcher",
            purpose="research",
            permission_scope="research_public",
            workflow_id="market_data_access_and_permission_management",
            valid_from="2026-03-01",
            valid_until="2026-12-31",
            workspace_target="desktop_shell.workspace",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/lineage",
        ),
        DatasetAccessGrant(
            grant_id="grant_tick_feature_quant_research",
            entry_id="futures_tick_trades_cffex_if",
            role_id="quant_researcher",
            purpose="feature_engineering",
            permission_scope="research_restricted",
            workflow_id="sequence_cleaning_and_feature_construction",
            valid_from="2026-03-16",
            valid_until="2026-12-31",
            workspace_target="project_space",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/lineage",
        ),
        DatasetAccessGrant(
            grant_id="grant_order_book_derivatives_engineer",
            entry_id="options_l2_order_book_sse50etf",
            role_id="financial_engineering_algorithm_engineer",
            purpose="pricing_research",
            permission_scope="desk_restricted",
            workflow_id="pricing_and_calibration_experiments",
            valid_from="2026-03-16",
            valid_until="2026-12-31",
            workspace_target="project_space",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/lineage",
        ),
        DatasetAccessGrant(
            grant_id="grant_curve_panel_rates_engineer",
            entry_id="cny_irs_yield_curve_panel",
            role_id="financial_engineering_algorithm_engineer",
            purpose="curve_calibration",
            permission_scope="desk_restricted",
            workflow_id="pricing_and_calibration_experiments",
            valid_from="2026-03-16",
            valid_until="2026-12-31",
            workspace_target="project_space",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/lineage",
        ),
        DatasetAccessGrant(
            grant_id="grant_factor_pack_quant_research",
            entry_id="cn_equity_style_factor_pack",
            role_id="quant_researcher",
            purpose="factor_research",
            permission_scope="research_restricted",
            workflow_id="sequence_cleaning_and_feature_construction",
            valid_from="2026-03-16",
            valid_until="2026-12-31",
            workspace_target="desktop_shell.workspace",
            diagnostic_asset="market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/diagnostics",
            lineage_asset="market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/lineage",
        ),
    )


def hala_finance_market_data_dataset_access_grant_find(grant_id: str) -> Optional[DatasetAccessGrant]:
    return hala_finance_market_data_dataset_access_registry().find_grant(grant_id)


def hala_finance_market_data_dataset_access_registry() -> DatasetAccessGrantRegistry:
    grants = hala_finance_market_data_dataset_access_grants()
    catalog_entries = hala_finance_market_data_catalog_entries()
    covered_entries = tuple(
        entry.entry_id for entry in catalog_entries if any(grant.entry_id == entry.entry_id for grant in grants)
    )
    uncovered_entries = tuple(entry.entry_id for entry in catalog_entries if entry.entry_id not in covered_entries)
    roles = tuple(dict.fromkeys(grant.role_id for grant in grants))
    permission_scopes = tuple(dict.fromkeys(grant.permission_scope for grant in grants))
    coverage_ratio = len(covered_entries) / len(catalog_entries) if catalog_entries else 0.0
    return DatasetAccessGrantRegistry(
        asset_id="dataset_access_grant",
        grants=grants,
        workflow_bindings=(
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ),
        covered_entries=covered_entries,
        uncovered_entries=uncovered_entries,
        roles=roles,
        permission_scopes=permission_scopes,
        catalog_entry_coverage_ratio=coverage_ratio,
        audit_asset="market_data_directory/dataset_access_grant_registry/audit_log",
        diagnostics=(
            _info(
                "HALA_FINANCE_MARKET_DATA_PERMISSION_GOVERNANCE_READY",
                "dataset access grant registry is frozen as a formal permission-governance object with catalog coverage and role scope traceability",
                grant_count=len(grants),
                covered_entry_count=len(covered_entries),
                uncovered_entry_count=len(uncovered_entries),
                role_count=len(roles),
                permission_scope_count=len(permission_scopes),
                coverage_ratio=coverage_ratio,
            ),
        ),
    )


def hala_finance_market_data_dataset_access_registry_json() -> str:
    registry = hala_finance_market_data_dataset_access_registry()
    return json.dumps(registry.to_dict(), ensure_ascii=True, indent=2)


def hala_finance_market_data_request_access(
    entry_id: str,
    role_id: str,
    purpose: str,
    session_date: str,
) -> MarketDataAccessDecision:
    return hala_finance_market_data_request_access_for_format(
        entry_id,
        role_id,
        purpose,
        session_date,
        None,
    )


def hala_finance_market_data_request_access_for_format(
    entry_id: str,
    role_id: str,
    purpose: str,
    session_date: str,
    requested_format: Optional[str],
) -> MarketDataAccessDecision:
    return hala_finance_market_data_dataset_access_registry().authorize(
        entry_id,
        role_id,
        purpose,
        session_date,
        requested_format,
    )


def hala_finance_market_data_trading_calendar_service() -> TradingCalendarService:
    sessions = (
        TradingCalendarSession("2026-03-16", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-17", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-18", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-19", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-20", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-23", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-24", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-25", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-26", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
        TradingCalendarSession("2026-03-27", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai"),
    )
    return TradingCalendarService(
        calendar_id="cn_trading_calendar_core",
        exchange="SSE/SZSE",
        timezone="Asia/Shanghai",
        sessions=sessions,
        workflow_bindings=(
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ),
        diagnostics=(
            _info(
                "HALA_FINANCE_MARKET_DATA_CALENDAR_WORKFLOW_BOUND",
                "trading calendar service is bound to all required finance workflows",
                session_count=len(sessions),
            ),
        ),
    )


def hala_finance_market_data_trading_calendar_sessions() -> Tuple[TradingCalendarSession, ...]:
    return hala_finance_market_data_trading_calendar_service().sessions


def hala_finance_market_data_trading_calendar_session_find(session_date: str) -> Optional[TradingCalendarSession]:
    return hala_finance_market_data_trading_calendar_service().find_session(session_date)


def hala_finance_market_data_trading_calendar_is_session(session_date: str) -> bool:
    return hala_finance_market_data_trading_calendar_service().is_session(session_date)


def hala_finance_market_data_trading_calendar_session_span(
    start_date: str,
    end_date: str,
) -> Tuple[TradingCalendarSession, ...]:
    return hala_finance_market_data_trading_calendar_service().session_span(start_date, end_date)


def hala_finance_market_data_trading_calendar_roll_window(anchor_date: str) -> TradingCalendarRollWindow:
    return hala_finance_market_data_trading_calendar_service().roll_window(anchor_date)


def hala_finance_market_data_trading_calendar_schedule(
    workflow_id: str,
    anchor_date: str,
) -> TradingCalendarWorkflowSchedule:
    workflow = hala_finance_market_data_workflow_contract_find(workflow_id)
    roll_window = hala_finance_market_data_trading_calendar_roll_window(anchor_date)
    resolved_workflow_id = workflow.workflow_id if workflow is not None else workflow_id
    workspace_target = _MARKET_DATA_WORKFLOW_EXECUTION_TARGETS.get(resolved_workflow_id)
    diagnostics = list(roll_window.diagnostics)

    if workflow is None:
        diagnostics.append(
            _warning(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_NOT_FOUND",
                "workflow schedule could not be prepared because the workflow is unknown",
                workflow_id=workflow_id,
            )
        )
        return TradingCalendarWorkflowSchedule(
            workflow_id=workflow_id,
            anchor_date=anchor_date,
            effective_session_date=None,
            previous_session_date=None,
            next_session_date=None,
            settlement_cutoff=None,
            workspace_target=workspace_target,
            required_objects=(),
            outputs=(),
            diagnostics=tuple(diagnostics),
        )

    if roll_window.effective_session_date is None:
        diagnostics.append(
            _warning(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_MISSING",
                "workflow schedule could not be bound to a trading session",
                workflow_id=resolved_workflow_id,
                anchor_date=anchor_date,
            )
        )
    else:
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
                "workflow schedule is bound to the trading calendar service",
                workflow_id=resolved_workflow_id,
                effective_session_date=roll_window.effective_session_date,
                workspace_target=workspace_target,
            )
        )

    return TradingCalendarWorkflowSchedule(
        workflow_id=resolved_workflow_id,
        anchor_date=anchor_date,
        effective_session_date=roll_window.effective_session_date,
        previous_session_date=roll_window.previous_session_date,
        next_session_date=roll_window.next_session_date,
        settlement_cutoff=roll_window.settlement_cutoff,
        workspace_target=workspace_target,
        required_objects=workflow.required_objects,
        outputs=workflow.outputs,
        diagnostics=tuple(diagnostics),
    )


def hala_finance_market_data_trading_calendar_schedule_all(
    anchor_date: str,
) -> Tuple[TradingCalendarWorkflowSchedule, ...]:
    return tuple(
        hala_finance_market_data_trading_calendar_schedule(workflow.workflow_id, anchor_date)
        for workflow in hala_finance_market_data_workflow_contracts()
    )


def hala_finance_market_data_trading_calendar_schedule_examples() -> Tuple[TradingCalendarWorkflowSchedule, ...]:
    return (
        hala_finance_market_data_trading_calendar_schedule(
            "market_data_access_and_permission_management",
            "2026-03-21",
        ),
        hala_finance_market_data_trading_calendar_schedule(
            "sequence_cleaning_and_feature_construction",
            "2026-03-20",
        ),
        hala_finance_market_data_trading_calendar_schedule(
            "pricing_and_calibration_experiments",
            "2026-03-22",
        ),
    )


def hala_finance_market_data_trading_calendar_service_coverage() -> TradingCalendarServiceCoverage:
    service = hala_finance_market_data_trading_calendar_service()
    public_workflows = tuple(
        workflow.workflow_id
        for workflow in hala_finance_market_data_workflow_contracts()
        if workflow.commitment == MarketDataCommitmentLevel.PUBLIC_MAINLINE
    )
    covered_workflows = tuple(
        binding.workflow_id
        for binding in hala_finance_market_data_workflow_bindings()
        if binding.calendar_id == service.calendar_id and binding.workflow_id in public_workflows
    )
    uncovered_workflows = tuple(
        workflow_id for workflow_id in public_workflows if workflow_id not in covered_workflows
    )
    coverage_ratio = len(covered_workflows) / float(len(public_workflows)) if public_workflows else 1.0
    diagnostics: Tuple[DiagnosticRecord, ...]
    if uncovered_workflows:
        diagnostics = (
            _warning(
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_INCOMPLETE",
                "the trading calendar service does not yet directly cover every public workflow",
                covered_workflow_count=len(covered_workflows),
                public_workflow_count=len(public_workflows),
                uncovered_workflows=uncovered_workflows,
            ),
        )
    else:
        diagnostics = (
            _info(
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
                "the trading calendar service directly serves every public workflow in the foundation stage",
                covered_workflow_count=len(covered_workflows),
                public_workflow_count=len(public_workflows),
                coverage_ratio=coverage_ratio,
            ),
        )
    return TradingCalendarServiceCoverage(
        calendar_id=service.calendar_id,
        public_workflows=public_workflows,
        covered_workflows=covered_workflows,
        uncovered_workflows=uncovered_workflows,
        coverage_ratio=coverage_ratio,
        evidence_bindings=tuple(
            binding.binding_id
            for binding in hala_finance_market_data_workflow_bindings()
            if binding.calendar_id == service.calendar_id and binding.workflow_id in covered_workflows
        ),
        diagnostics=diagnostics,
    )


def hala_finance_market_data_trading_calendar_schedule_feedback_bundle(
    anchor_date: str,
) -> TradingCalendarScheduleFeedbackBundle:
    coverage = hala_finance_market_data_trading_calendar_service_coverage()
    schedules = hala_finance_market_data_trading_calendar_schedule_all(anchor_date)
    schedules_by_workflow = {schedule.workflow_id: schedule for schedule in schedules}
    public_schedules = tuple(
        schedules_by_workflow[workflow_id]
        for workflow_id in coverage.public_workflows
        if workflow_id in schedules_by_workflow
    )
    missing_schedule_workflows = tuple(
        workflow_id
        for workflow_id in coverage.public_workflows
        if workflow_id not in schedules_by_workflow
    )
    diagnostics = list(coverage.diagnostics)
    if missing_schedule_workflows:
        diagnostics.append(
            _warning(
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_FEEDBACK_BUNDLE_INCOMPLETE",
                "the trading calendar feedback bundle is missing normalized schedules for one or more public workflows",
                anchor_date=anchor_date,
                missing_schedule_workflows=missing_schedule_workflows,
                public_schedule_count=len(public_schedules),
                public_workflow_count=len(coverage.public_workflows),
            )
        )
    else:
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_FEEDBACK_BUNDLE_READY",
                "the trading calendar feedback bundle freezes normalized workflow schedules, coverage, and evidence bindings for all public workflows",
                anchor_date=anchor_date,
                public_schedule_count=len(public_schedules),
                covered_workflow_count=len(coverage.covered_workflows),
                public_workflow_count=len(coverage.public_workflows),
                coverage_ratio=coverage.coverage_ratio,
                evidence_binding_count=len(coverage.evidence_bindings),
                asset_path=_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ASSET,
            )
        )
    return TradingCalendarScheduleFeedbackBundle(
        asset_id="trading_calendar_schedule_feedback_bundle",
        asset_path=_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ASSET,
        anchor_date=anchor_date,
        calendar_id=coverage.calendar_id,
        public_workflows=coverage.public_workflows,
        schedules=public_schedules,
        covered_workflows=coverage.covered_workflows,
        uncovered_workflows=coverage.uncovered_workflows,
        coverage_ratio=coverage.coverage_ratio,
        evidence_bindings=coverage.evidence_bindings,
        diagnostics=tuple(diagnostics),
    )


def hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json(
    anchor_date: str,
) -> str:
    bundle = hala_finance_market_data_trading_calendar_schedule_feedback_bundle(anchor_date)
    return json.dumps(bundle.to_dict(), ensure_ascii=True, indent=2)


def hala_finance_market_data_yield_curve_panel_warehouse() -> YieldCurvePanelWarehouse:
    versions = (
        YieldCurvePanelVersion(
            "curve.cny_irs.20260318.v1",
            "2026-03-18",
            "curve_batch_20260318_1730",
            "pass_with_warnings",
            "lineage-a91f3c5d",
            "parquet_arrow_dense_panel",
        ),
        YieldCurvePanelVersion(
            "curve.cny_irs.20260319.v2",
            "2026-03-19",
            "curve_batch_20260319_1730",
            "pass",
            "lineage-b83c1f04",
            "parquet_arrow_dense_panel",
        ),
        YieldCurvePanelVersion(
            "curve.cny_irs.20260320.v3",
            "2026-03-20",
            "curve_batch_20260320_1730",
            "pass",
            "lineage-c62e4ad2",
            "parquet_arrow_dense_panel",
        ),
    )
    return YieldCurvePanelWarehouse(
        warehouse_id="cny_irs_yield_curve_panel_warehouse",
        curve_family="irs_zero_curve",
        currency="CNY",
        versions=versions,
        metadata_asset="fixed_income/yield_curve_panel_warehouse/metadata",
        diagnostics_asset="fixed_income/yield_curve_panel_warehouse/diagnostics",
        lineage_asset="fixed_income/yield_curve_panel_warehouse/lineage",
        unit="percent",
        storage_layout="parquet_arrow_hdf5",
        interpolation_policy="shape_preserving_linear_in_log_discount",
        workspace_targets=("project_space", "desktop_shell.workspace"),
        diagnostics=(
            _info(
                "HALA_FINANCE_YIELD_PANEL_VERSION_TRACE_READY",
                "yield curve panel warehouse retains metadata, diagnostics, and lineage versions",
                versions=len(versions),
            ),
        ),
    )


def hala_finance_market_data_yield_curve_panel_versions() -> Tuple[YieldCurvePanelVersion, ...]:
    return hala_finance_market_data_yield_curve_panel_warehouse().versions


def hala_finance_market_data_yield_curve_panel_version_find(
    version_id: str,
) -> Optional[YieldCurvePanelVersion]:
    return hala_finance_market_data_yield_curve_panel_warehouse().find_version(version_id)


def hala_finance_market_data_yield_curve_panel_version_on_or_before(
    asof_date: str,
) -> Optional[YieldCurvePanelVersion]:
    return hala_finance_market_data_yield_curve_panel_warehouse().version_on_or_before(asof_date)


def hala_finance_market_data_yield_curve_panel_versions_for_diagnostic_status(
    diagnostic_status: str,
) -> Tuple[YieldCurvePanelVersion, ...]:
    return hala_finance_market_data_yield_curve_panel_warehouse().versions_for_diagnostic_status(
        diagnostic_status
    )


def hala_finance_market_data_yield_curve_panel_versions_for_storage_layout(
    storage_layout: str,
) -> Tuple[YieldCurvePanelVersion, ...]:
    return hala_finance_market_data_yield_curve_panel_warehouse().versions_for_storage_layout(
        storage_layout
    )


def hala_finance_market_data_yield_curve_panel_warehouse_archives_format(
    format_name: str,
) -> bool:
    return hala_finance_market_data_yield_curve_panel_warehouse().archives_format(format_name)


def hala_finance_market_data_yield_curve_panel_diagnostics_summary() -> YieldCurvePanelDiagnosticsSummary:
    warehouse = hala_finance_market_data_yield_curve_panel_warehouse()
    status_counts = warehouse.diagnostic_status_counts()
    return YieldCurvePanelDiagnosticsSummary(
        warehouse_id=warehouse.warehouse_id,
        latest_version_id=warehouse.latest_version().version_id,
        total_version_count=len(warehouse.versions),
        passing_version_count=status_counts.get("pass", 0),
        warning_version_count=status_counts.get("pass_with_warnings", 0),
        failing_version_count=sum(
            count for status, count in status_counts.items() if status not in {"pass", "pass_with_warnings"}
        ),
        metadata_asset=warehouse.metadata_asset,
        diagnostics_asset=warehouse.diagnostics_asset,
        lineage_asset=warehouse.lineage_asset,
    )


def hala_finance_market_data_yield_curve_panel_warehouse_snapshot() -> Dict[str, Any]:
    warehouse = hala_finance_market_data_yield_curve_panel_warehouse()
    return {
        "asset_id": "yield_curve_panel_warehouse",
        "asset_path": warehouse.asset_path,
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "warehouse": warehouse.to_dict(),
        "diagnostics_summary": hala_finance_market_data_yield_curve_panel_diagnostics_summary().to_dict(),
        "latest_version": warehouse.latest_version().to_dict(),
        "diagnostic_status_counts": warehouse.diagnostic_status_counts(),
    }


def hala_finance_market_data_yield_curve_panel_warehouse_json() -> str:
    return json.dumps(
        hala_finance_market_data_yield_curve_panel_warehouse_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


_YIELD_CURVE_FITTING_THRESHOLD_BPS = 0.5


def hala_finance_market_data_yield_curve_fitting_quotes() -> Tuple[MarketDataYieldCurveFittingQuote, ...]:
    version_id = hala_finance_market_data_yield_curve_panel_warehouse().latest_version().version_id
    source_asset = "fixed_income/yield_curve_panel_warehouse"
    return (
        MarketDataYieldCurveFittingQuote(
            "curve_fit_access_3m",
            "market_data_access_and_permission_management",
            version_id,
            0.25,
            1.820,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_access_6m",
            "market_data_access_and_permission_management",
            version_id,
            0.50,
            1.865,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_access_12m",
            "market_data_access_and_permission_management",
            version_id,
            1.00,
            1.940,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_access_24m",
            "market_data_access_and_permission_management",
            version_id,
            2.00,
            2.080,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_access_60m",
            "market_data_access_and_permission_management",
            version_id,
            5.00,
            2.325,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_feature_3m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            0.25,
            1.822,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_feature_6m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            0.50,
            1.867,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_feature_12m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            1.00,
            1.943,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_feature_24m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            2.00,
            2.083,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_feature_60m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            5.00,
            2.328,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_pricing_3m",
            "pricing_and_calibration_experiments",
            version_id,
            0.25,
            1.819,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_pricing_6m",
            "pricing_and_calibration_experiments",
            version_id,
            0.50,
            1.864,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_pricing_12m",
            "pricing_and_calibration_experiments",
            version_id,
            1.00,
            1.939,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_pricing_24m",
            "pricing_and_calibration_experiments",
            version_id,
            2.00,
            2.081,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
        MarketDataYieldCurveFittingQuote(
            "curve_fit_pricing_60m",
            "pricing_and_calibration_experiments",
            version_id,
            5.00,
            2.327,
            source_asset,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
        ),
    )


def hala_finance_market_data_yield_curve_fitting_query_sample() -> Tuple[MarketDataYieldCurveFittingQuery, ...]:
    return (
        MarketDataYieldCurveFittingQuery("curve_fit_query_3m", 0.25),
        MarketDataYieldCurveFittingQuery("curve_fit_query_9m", 0.75),
        MarketDataYieldCurveFittingQuery("curve_fit_query_18m", 1.50),
        MarketDataYieldCurveFittingQuery("curve_fit_query_42m", 3.50),
        MarketDataYieldCurveFittingQuery("curve_fit_query_60m", 5.00),
    )


def hala_finance_market_data_yield_curve_fitted_reference_sample(
) -> Tuple[MarketDataYieldCurveFittedRow, ...]:
    version_id = hala_finance_market_data_yield_curve_panel_warehouse().latest_version().version_id
    return (
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_3m",
            "market_data_access_and_permission_management",
            version_id,
            0.25,
            1.820000000000,
            0.995460335568,
            0.25,
            0.25,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_3m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            0.25,
            1.822000000000,
            0.995455358279,
            0.25,
            0.25,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_3m",
            "pricing_and_calibration_experiments",
            version_id,
            0.25,
            1.819000000000,
            0.995462824222,
            0.25,
            0.25,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_9m",
            "market_data_access_and_permission_management",
            version_id,
            0.75,
            1.915000000000,
            0.985740148685,
            0.50,
            1.00,
            "log_discount_linear",
            0.366666666667,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_9m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            0.75,
            1.917666666667,
            0.985720434079,
            0.50,
            1.00,
            "log_discount_linear",
            0.366666666667,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_9m",
            "pricing_and_calibration_experiments",
            version_id,
            0.75,
            1.914000000000,
            0.985747541764,
            0.50,
            1.00,
            "log_discount_linear",
            0.366666666667,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_18m",
            "market_data_access_and_permission_management",
            version_id,
            1.50,
            2.033333333333,
            0.969960432067,
            1.00,
            2.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_18m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            1.50,
            2.036333333333,
            0.969916784830,
            1.00,
            2.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_18m",
            "pricing_and_calibration_experiments",
            version_id,
            1.50,
            2.033666666667,
            0.969955582277,
            1.00,
            2.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_42m",
            "market_data_access_and_permission_management",
            version_id,
            3.50,
            2.255000000000,
            0.924109230038,
            2.00,
            5.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_42m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            3.50,
            2.258000000000,
            0.924012203663,
            2.00,
            5.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_42m",
            "pricing_and_calibration_experiments",
            version_id,
            3.50,
            2.256714285714,
            0.924053785148,
            2.00,
            5.00,
            "log_discount_linear",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_60m",
            "market_data_access_and_permission_management",
            version_id,
            5.00,
            2.325000000000,
            0.890252632317,
            5.00,
            5.00,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_60m",
            "sequence_cleaning_and_feature_construction",
            version_id,
            5.00,
            2.328000000000,
            0.890119104437,
            5.00,
            5.00,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
        MarketDataYieldCurveFittedRow(
            "curve_fit_query_60m",
            "pricing_and_calibration_experiments",
            version_id,
            5.00,
            2.327000000000,
            0.890163611505,
            5.00,
            5.00,
            "exact_match",
            0.300000000000,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
        ),
    )


def _yield_curve_fitting_bucket_bounds(anchor_tenors: Sequence[float], target_tenor: float) -> Tuple[float, float]:
    lower = None
    upper = None
    for tenor in anchor_tenors:
        if tenor <= target_tenor or _market_data_float_close(tenor, target_tenor, 1.0e-12):
            lower = float(tenor)
        if upper is None and (tenor >= target_tenor or _market_data_float_close(tenor, target_tenor, 1.0e-12)):
            upper = float(tenor)
    if lower is None or upper is None:
        raise ValueError("yield curve fitting query is outside the anchor tenor domain")
    return float(lower), float(upper)


def _yield_curve_fitting_log_discount(zero_rate_percent: float, tenor_years: float) -> float:
    return -(float(zero_rate_percent) / 100.0) * float(tenor_years)


def hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
    quotes: Sequence[MarketDataYieldCurveFittingQuote],
    queries: Sequence[MarketDataYieldCurveFittingQuery],
) -> MarketDataYieldCurveFittingResult:
    input_quotes = tuple(quotes)
    input_queries = tuple(queries)
    if not input_quotes:
        return MarketDataYieldCurveFittingResult(
            fitted_rows=(),
            summary=MarketDataYieldCurveFittingSummary(
                lane_id="yield_curve_fitting_bridge_evaluation",
                acceptance_case_id="yield_curve_fitting_bridge_validation",
                sample_asset="internal_samples/yield_curve_fitting_bridge_validation",
                version_id="",
                workflow_count=0,
                quote_count=0,
                query_count=len(input_queries),
                fitted_row_count=0,
                exact_match_count=0,
                interpolated_count=0,
                min_fitted_zero_rate_percent=0.0,
                max_fitted_zero_rate_percent=0.0,
                min_discount_factor=0.0,
                max_discount_factor=0.0,
                max_abs_reference_error_bps=0.0,
                max_cross_workflow_delta_gap_bps=0.0,
                threshold_bps=_YIELD_CURVE_FITTING_THRESHOLD_BPS,
                diagnostic_code="HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_EMPTY",
            ),
        )

    version_ids = {quote.version_id for quote in input_quotes}
    if len(version_ids) != 1:
        raise ValueError("yield curve fitting bridge evaluation expects a single version_id per batch")

    workflow_quotes: Dict[str, Tuple[MarketDataYieldCurveFittingQuote, ...]] = {}
    workflow_order = []
    for quote in input_quotes:
        if quote.tenor_years <= 0.0:
            raise ValueError("yield curve fitting quotes require positive tenor_years")
        if quote.zero_rate_percent <= 0.0:
            raise ValueError("yield curve fitting quotes require positive zero_rate_percent")
        if quote.workflow_id not in workflow_quotes:
            workflow_quotes[quote.workflow_id] = ()
            workflow_order.append(quote.workflow_id)
        workflow_quotes[quote.workflow_id] = workflow_quotes[quote.workflow_id] + (quote,)

    sorted_quotes: Dict[str, Tuple[MarketDataYieldCurveFittingQuote, ...]] = {}
    for workflow_id in workflow_order:
        ordered = tuple(sorted(workflow_quotes[workflow_id], key=lambda item: float(item.tenor_years)))
        for left, right in zip(ordered, ordered[1:]):
            if _market_data_float_close(left.tenor_years, right.tenor_years, 1.0e-12):
                raise ValueError("yield curve fitting quotes require unique tenor_years within each workflow")
        sorted_quotes[workflow_id] = ordered

    if not input_queries:
        return MarketDataYieldCurveFittingResult(
            fitted_rows=(),
            summary=MarketDataYieldCurveFittingSummary(
                lane_id="yield_curve_fitting_bridge_evaluation",
                acceptance_case_id="yield_curve_fitting_bridge_validation",
                sample_asset="internal_samples/yield_curve_fitting_bridge_validation",
                version_id=next(iter(version_ids)),
                workflow_count=len(workflow_order),
                quote_count=len(input_quotes),
                query_count=0,
                fitted_row_count=0,
                exact_match_count=0,
                interpolated_count=0,
                min_fitted_zero_rate_percent=0.0,
                max_fitted_zero_rate_percent=0.0,
                min_discount_factor=0.0,
                max_discount_factor=0.0,
                max_abs_reference_error_bps=0.0,
                max_cross_workflow_delta_gap_bps=0.0,
                threshold_bps=_YIELD_CURVE_FITTING_THRESHOLD_BPS,
                diagnostic_code="HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_NO_QUERIES",
            ),
        )

    seen_queries = set()
    for query in input_queries:
        if query.query_id in seen_queries:
            raise ValueError("yield curve fitting queries require unique query_id values")
        if query.tenor_years <= 0.0:
            raise ValueError("yield curve fitting queries require positive tenor_years")
        seen_queries.add(query.query_id)

    version_id = next(iter(version_ids))
    exact_match_count = 0
    interpolated_count = 0
    fitted_rows = []
    min_zero_rate = float("inf")
    max_zero_rate = float("-inf")
    min_discount_factor = float("inf")
    max_discount_factor = float("-inf")

    for query in input_queries:
        for workflow_id in workflow_order:
            anchor_quotes = sorted_quotes[workflow_id]
            anchor_tenors = tuple(float(quote.tenor_years) for quote in anchor_quotes)
            lower_tenor, upper_tenor = _yield_curve_fitting_bucket_bounds(anchor_tenors, float(query.tenor_years))
            anchor_lookup = {float(quote.tenor_years): quote for quote in anchor_quotes}
            lower_quote = anchor_lookup[lower_tenor]
            upper_quote = anchor_lookup[upper_tenor]

            if _market_data_float_close(lower_tenor, upper_tenor, 1.0e-12):
                fitted_zero_rate = float(lower_quote.zero_rate_percent)
                interpolation_mode = "exact_match"
                exact_match_count += 1
            else:
                weight = (float(query.tenor_years) - lower_tenor) / (upper_tenor - lower_tenor)
                lower_log_discount = _yield_curve_fitting_log_discount(lower_quote.zero_rate_percent, lower_tenor)
                upper_log_discount = _yield_curve_fitting_log_discount(upper_quote.zero_rate_percent, upper_tenor)
                interpolated_log_discount = lower_log_discount + (weight * (upper_log_discount - lower_log_discount))
                fitted_zero_rate = (-interpolated_log_discount / float(query.tenor_years)) * 100.0
                interpolation_mode = "log_discount_linear"
                interpolated_count += 1

            discount_factor = math.exp(_yield_curve_fitting_log_discount(fitted_zero_rate, float(query.tenor_years)))
            min_zero_rate = min(min_zero_rate, fitted_zero_rate)
            max_zero_rate = max(max_zero_rate, fitted_zero_rate)
            min_discount_factor = min(min_discount_factor, discount_factor)
            max_discount_factor = max(max_discount_factor, discount_factor)
            fitted_rows.append(
                MarketDataYieldCurveFittedRow(
                    query_id=query.query_id,
                    workflow_id=workflow_id,
                    version_id=version_id,
                    tenor_years=float(query.tenor_years),
                    fitted_zero_rate_percent=float(fitted_zero_rate),
                    discount_factor=float(discount_factor),
                    lower_anchor_tenor_years=lower_tenor,
                    upper_anchor_tenor_years=upper_tenor,
                    interpolation_mode=interpolation_mode,
                    cross_workflow_delta_gap_bps=0.0,
                    diagnostic_code="HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
                )
            )

    gap_by_query: Dict[str, float] = {}
    for query in input_queries:
        query_rates = [
            row.fitted_zero_rate_percent for row in fitted_rows if row.query_id == query.query_id
        ]
        gap_by_query[query.query_id] = (
            (max(query_rates) - min(query_rates)) * 100.0 if query_rates else 0.0
        )

    finalized_rows = tuple(
        replace(row, cross_workflow_delta_gap_bps=gap_by_query[row.query_id])
        for row in fitted_rows
    )
    max_gap = max(gap_by_query.values()) if gap_by_query else 0.0
    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
        if max_gap <= _YIELD_CURVE_FITTING_THRESHOLD_BPS
        else "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_GAP_BREACH"
    )
    return MarketDataYieldCurveFittingResult(
        fitted_rows=finalized_rows,
        summary=MarketDataYieldCurveFittingSummary(
            lane_id="yield_curve_fitting_bridge_evaluation",
            acceptance_case_id="yield_curve_fitting_bridge_validation",
            sample_asset="internal_samples/yield_curve_fitting_bridge_validation",
            version_id=version_id,
            workflow_count=len(workflow_order),
            quote_count=len(input_quotes),
            query_count=len(input_queries),
            fitted_row_count=len(finalized_rows),
            exact_match_count=exact_match_count,
            interpolated_count=interpolated_count,
            min_fitted_zero_rate_percent=min_zero_rate,
            max_fitted_zero_rate_percent=max_zero_rate,
            min_discount_factor=min_discount_factor,
            max_discount_factor=max_discount_factor,
            max_abs_reference_error_bps=0.0,
            max_cross_workflow_delta_gap_bps=max_gap,
            threshold_bps=_YIELD_CURVE_FITTING_THRESHOLD_BPS,
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_yield_curve_fitting_bridge_sample() -> MarketDataYieldCurveFittingResult:
    result = hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
        hala_finance_market_data_yield_curve_fitting_quotes(),
        hala_finance_market_data_yield_curve_fitting_query_sample(),
    )
    reference = hala_finance_market_data_yield_curve_fitted_reference_sample()
    benchmark_ready = len(result.fitted_rows) == len(reference)
    max_abs_reference_error_bps = 0.0

    for actual, expected in zip(result.fitted_rows, reference):
        abs_reference_error_bps = abs(actual.fitted_zero_rate_percent - expected.fitted_zero_rate_percent) * 100.0
        max_abs_reference_error_bps = max(max_abs_reference_error_bps, abs_reference_error_bps)
        benchmark_ready = benchmark_ready and (
            actual.query_id == expected.query_id
            and actual.workflow_id == expected.workflow_id
            and actual.version_id == expected.version_id
            and actual.interpolation_mode == expected.interpolation_mode
            and _market_data_float_close(actual.tenor_years, expected.tenor_years, 1.0e-12)
            and _market_data_float_close(
                actual.fitted_zero_rate_percent, expected.fitted_zero_rate_percent, 1.0e-12
            )
            and _market_data_float_close(actual.discount_factor, expected.discount_factor, 1.0e-12)
            and _market_data_float_close(
                actual.lower_anchor_tenor_years, expected.lower_anchor_tenor_years, 1.0e-12
            )
            and _market_data_float_close(
                actual.upper_anchor_tenor_years, expected.upper_anchor_tenor_years, 1.0e-12
            )
            and _market_data_float_close(
                actual.cross_workflow_delta_gap_bps, expected.cross_workflow_delta_gap_bps, 1.0e-12
            )
        )

    diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY"
    if not benchmark_ready:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_MISMATCH"
    elif result.summary.max_cross_workflow_delta_gap_bps > _YIELD_CURVE_FITTING_THRESHOLD_BPS:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_GAP_BREACH"

    return MarketDataYieldCurveFittingResult(
        fitted_rows=result.fitted_rows,
        summary=replace(
            result.summary,
            max_abs_reference_error_bps=max_abs_reference_error_bps,
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_yield_curve_fitting_bridge_validation_snapshot() -> Dict[str, Any]:
    result = hala_finance_market_data_yield_curve_fitting_bridge_sample()
    return {
        "asset_id": "yield_curve_fitting_bridge_validation",
        "asset_path": "internal_samples/yield_curve_fitting_bridge_validation",
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "diagnostics_asset": "internal_samples/yield_curve_fitting_bridge_validation/diagnostics",
        "quotes": [quote.to_dict() for quote in hala_finance_market_data_yield_curve_fitting_quotes()],
        "queries": [query.to_dict() for query in hala_finance_market_data_yield_curve_fitting_query_sample()],
        "fitted_reference_rows": [
            row.to_dict() for row in hala_finance_market_data_yield_curve_fitted_reference_sample()
        ],
        "fitted_rows": [row.to_dict() for row in result.fitted_rows],
        "summary": result.summary.to_dict(),
    }


def hala_finance_market_data_yield_curve_fitting_bridge_validation_json() -> str:
    return json.dumps(
        hala_finance_market_data_yield_curve_fitting_bridge_validation_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_factor_library_asset() -> FactorLibraryAsset:
    factors = (
        FactorDefinition(
            "value_book_to_price",
            "Book To Price",
            "value",
            "daily",
            "quant_researcher",
            "factor_research/factor_library/value_book_to_price/methodology",
            "factor_research/factor_library/value_book_to_price/metadata",
            "factor_research/exposure_reports/latest",
        ),
        FactorDefinition(
            "quality_return_on_equity",
            "Return On Equity",
            "quality",
            "daily",
            "quant_researcher",
            "factor_research/factor_library/quality_return_on_equity/methodology",
            "factor_research/factor_library/quality_return_on_equity/metadata",
            "factor_research/exposure_reports/latest",
        ),
        FactorDefinition(
            "low_volatility_63d",
            "Low Volatility 63d",
            "low_volatility",
            "daily",
            "quant_researcher",
            "factor_research/factor_library/low_volatility_63d/methodology",
            "factor_research/factor_library/low_volatility_63d/metadata",
            "factor_research/exposure_reports/latest",
        ),
        FactorDefinition(
            "liquidity_turnover_21d",
            "Turnover 21d",
            "liquidity",
            "daily",
            "quant_researcher",
            "factor_research/factor_library/liquidity_turnover_21d/methodology",
            "factor_research/factor_library/liquidity_turnover_21d/metadata",
            "factor_research/exposure_reports/latest",
        ),
    )
    return FactorLibraryAsset(
        asset_id="factor_library",
        factor_set_id="cn_equity_style_factor_pack",
        factors=factors,
        supported_workflows=("sequence_cleaning_and_feature_construction", "pricing_and_calibration_experiments"),
        diagnostics=(
            _info(
                "HALA_FINANCE_FACTOR_LIBRARY_OBJECT_FROZEN",
                "factor library and exposure report are formal object types",
                factor_count=len(factors),
            ),
        ),
    )


def hala_finance_market_data_factor_definitions() -> Tuple[FactorDefinition, ...]:
    return hala_finance_market_data_factor_library_asset().factors


def hala_finance_market_data_factor_definition_find(factor_id: str) -> Optional[FactorDefinition]:
    return hala_finance_market_data_factor_library_asset().find_factor(factor_id)


def hala_finance_market_data_factor_exposure_reports() -> Tuple[FactorExposureReport, ...]:
    return (
        FactorExposureReport(
            report_id="factor_exposure.cn_a.large_cap.2026-03-18",
            factor_set_id="cn_equity_style_factor_pack",
            universe_id="cn_a_large_cap",
            asof_date="2026-03-18",
            methodology_version="hala.factor.exposure.v1",
            exposures=(
                FactorExposure("value_book_to_price", 0.79, 0.87, "stable"),
                FactorExposure("quality_return_on_equity", 0.33, 0.41, "stable"),
                FactorExposure("low_volatility_63d", -0.25, 0.31, "stable"),
                FactorExposure("liquidity_turnover_21d", 0.22, 0.31, "watch"),
            ),
            diagnostics_asset="factor_research/exposure_reports/2026-03-18/diagnostics",
            lineage_asset="factor_research/exposure_reports/2026-03-18/lineage",
            diagnostics=(
                _info(
                    "HALA_FINANCE_FACTOR_EXPOSURE_DIAGNOSTICS_READY",
                    "exposure report carries diagnostics and lineage references",
                    factor_count=4,
                ),
            ),
            asset_path="factor_research/exposure_reports/2026-03-18",
        ),
        FactorExposureReport(
            report_id="factor_exposure.cn_a.large_cap.2026-03-19",
            factor_set_id="cn_equity_style_factor_pack",
            universe_id="cn_a_large_cap",
            asof_date="2026-03-19",
            methodology_version="hala.factor.exposure.v1",
            exposures=(
                FactorExposure("value_book_to_price", 0.81, 0.89, "stable"),
                FactorExposure("quality_return_on_equity", 0.35, 0.43, "stable"),
                FactorExposure("low_volatility_63d", -0.27, 0.33, "stable"),
                FactorExposure("liquidity_turnover_21d", 0.2, 0.29, "watch"),
            ),
            diagnostics_asset="factor_research/exposure_reports/2026-03-19/diagnostics",
            lineage_asset="factor_research/exposure_reports/2026-03-19/lineage",
            diagnostics=(
                _info(
                    "HALA_FINANCE_FACTOR_EXPOSURE_DIAGNOSTICS_READY",
                    "exposure report carries diagnostics and lineage references",
                    factor_count=4,
                ),
            ),
            asset_path="factor_research/exposure_reports/2026-03-19",
        ),
        FactorExposureReport(
            report_id="factor_exposure.cn_a.large_cap.2026-03-20",
            factor_set_id="cn_equity_style_factor_pack",
            universe_id="cn_a_large_cap",
            asof_date="2026-03-20",
            methodology_version="hala.factor.exposure.v1",
            exposures=(
                FactorExposure("value_book_to_price", 0.84, 0.91, "stable"),
                FactorExposure("quality_return_on_equity", 0.37, 0.44, "stable"),
                FactorExposure("low_volatility_63d", -0.29, 0.35, "stable"),
                FactorExposure("liquidity_turnover_21d", 0.18, 0.27, "watch"),
            ),
            diagnostics_asset="factor_research/exposure_reports/latest/diagnostics",
            lineage_asset="factor_research/exposure_reports/latest/lineage",
            diagnostics=(
                _info(
                    "HALA_FINANCE_FACTOR_EXPOSURE_DIAGNOSTICS_READY",
                    "exposure report carries diagnostics and lineage references",
                    factor_count=4,
                ),
            ),
            asset_path="factor_research/exposure_reports/latest",
        ),
    )


def hala_finance_market_data_factor_exposure_report_find(
    report_id: str,
) -> Optional[FactorExposureReport]:
    normalized = _normalize_market_data_token(report_id)
    for report in hala_finance_market_data_factor_exposure_reports():
        if _normalize_market_data_token(report.report_id) == normalized:
            return report
    return None


def hala_finance_market_data_factor_exposure_report_on_or_before(
    asof_date: str,
) -> Optional[FactorExposureReport]:
    matched = None
    for report in hala_finance_market_data_factor_exposure_reports():
        if report.asof_date <= asof_date:
            matched = report
        else:
            break
    return matched


def hala_finance_market_data_exposure_report_sample() -> FactorExposureReport:
    return hala_finance_market_data_factor_exposure_reports()[-1]


def hala_finance_market_data_factor_exposures() -> Tuple[FactorExposure, ...]:
    return hala_finance_market_data_exposure_report_sample().exposures


def hala_finance_market_data_factor_exposure_find(factor_id: str) -> Optional[FactorExposure]:
    return hala_finance_market_data_exposure_report_sample().find_exposure(factor_id)


def hala_finance_market_data_factor_exposure_report_summary() -> FactorExposureReportSummary:
    report = hala_finance_market_data_exposure_report_sample()
    return _factor_exposure_report_summary_from_report(report)


def _factor_exposure_report_summary_from_report(
    report: FactorExposureReport,
) -> FactorExposureReportSummary:
    return FactorExposureReportSummary(
        report_id=report.report_id,
        factor_set_id=report.factor_set_id,
        universe_id=report.universe_id,
        factor_count=len(report.exposures),
        watch_factor_count=len(report.watch_exposures()),
        largest_abs_exposure=report.largest_abs_exposure(),
        diagnostics_asset=report.diagnostics_asset,
        lineage_asset=report.lineage_asset,
    )


def _market_data_sequence_lane_factor_assets(
    anchor_date: Optional[str] = None,
) -> Tuple[
    MarketDataWorkflowSessionAssetBundle,
    FactorLibraryAsset,
    FactorExposureReport,
    FactorLibraryExposureBundleAsset,
]:
    workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
        "sequence_cleaning_and_feature_construction",
        _MARKET_DATA_SEQUENCE_PUBLIC_SAMPLE_ROLE_ID,
        anchor_date or _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
    )
    factor_library = workflow_bundle.factor_library
    if factor_library is None:
        raise ValueError("sequence workflow session bundle must resolve factor_library")
    factor_exposure_report = workflow_bundle.factor_exposure_report
    if factor_exposure_report is None:
        raise ValueError("sequence workflow session bundle must resolve factor_exposure_report")
    factor_library_exposure_bundle = workflow_bundle.factor_library_exposure_bundle
    if factor_library_exposure_bundle is None:
        raise ValueError(
            "sequence workflow session bundle must resolve factor_library_exposure_bundle"
        )
    return (
        workflow_bundle,
        factor_library,
        factor_exposure_report,
        factor_library_exposure_bundle,
    )


def _factor_library_exposure_bundle_from_assets(
    factor_library: FactorLibraryAsset,
    factor_exposure_report: FactorExposureReport,
) -> FactorLibraryExposureBundleAsset:
    summary = _factor_exposure_report_summary_from_report(factor_exposure_report)
    factor_ids = tuple(factor.factor_id for factor in factor_library.factors)
    watch_factor_ids = tuple(
        exposure.factor_id for exposure in factor_exposure_report.watch_exposures()
    )
    return FactorLibraryExposureBundleAsset(
        asset_id="factor_library_exposure_bundle",
        display_name="Factor Library Exposure Bundle",
        workflow_id="sequence_cleaning_and_feature_construction",
        factor_library=factor_library,
        factor_exposure_report=factor_exposure_report,
        factor_exposure_report_summary=summary,
        frozen_formal_objects=("factor_library", "factor_exposure_report"),
        factor_ids=factor_ids,
        watch_factor_ids=watch_factor_ids,
        template_consumers=("desktop_shell.workspace", "project_space"),
        diagnostics=(
            _info(
                "HALA_FINANCE_FACTOR_LIBRARY_EXPOSURE_BUNDLE_READY",
                "factor library and exposure report are frozen as a reusable template bundle",
                factor_count=len(factor_ids),
                watch_factor_count=len(watch_factor_ids),
                workflow_id="sequence_cleaning_and_feature_construction",
            ),
        ),
    )


def hala_finance_market_data_factor_library_asset_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_factor_library_asset().to_dict()


def hala_finance_market_data_factor_library_asset_json() -> str:
    return json.dumps(
        hala_finance_market_data_factor_library_asset_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_factor_exposure_report_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_exposure_report_sample().to_dict()


def hala_finance_market_data_factor_exposure_report_json() -> str:
    return json.dumps(
        hala_finance_market_data_factor_exposure_report_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_factor_library_exposure_bundle_asset(
    asof_date: Optional[str] = None,
) -> FactorLibraryExposureBundleAsset:
    _, _, _, factor_library_exposure_bundle = _market_data_sequence_lane_factor_assets(
        asof_date
    )
    return factor_library_exposure_bundle


def hala_finance_market_data_factor_library_exposure_bundle_snapshot(
    asof_date: Optional[str] = None,
) -> Dict[str, Any]:
    return hala_finance_market_data_factor_library_exposure_bundle_asset(asof_date).to_dict()


def hala_finance_market_data_factor_library_exposure_bundle_json(
    asof_date: Optional[str] = None,
) -> str:
    return json.dumps(
        hala_finance_market_data_factor_library_exposure_bundle_snapshot(asof_date),
        ensure_ascii=True,
        indent=2,
    )


def _market_data_access_denied(
    entry_id: str,
    role_id: str,
    purpose: str,
    session_date: str,
    code: str,
    message: str,
    **context: Any,
) -> MarketDataAccessDecision:
    return MarketDataAccessDecision(
        requested_entry_id=entry_id,
        role_id=role_id,
        purpose=purpose,
        session_date=session_date,
        authorized=False,
        matched_grant_id=None,
        permission_scope=None,
        workflow_id=None,
        diagnostics=(
            _warning(
                code,
                message,
                entry_id=entry_id,
                role_id=role_id,
                purpose=purpose,
                **context,
            ),
        ),
    )


def _market_data_workflow_session_asset_bundle_path(
    workflow_id: str,
    role_id: str,
    effective_session_date: Optional[str],
) -> str:
    session_token = effective_session_date or "unbound_session"
    return (
        "market_data_directory/workflow_session_asset_bundle/"
        f"{_normalize_market_data_token(workflow_id)}/"
        f"{_normalize_market_data_token(role_id)}/"
        f"{session_token}"
    )


def hala_finance_market_data_workflow_session_asset_bundle(
    workflow_id: str,
    role_id: str,
    anchor_date: str,
) -> MarketDataWorkflowSessionAssetBundle:
    schedule = hala_finance_market_data_trading_calendar_schedule(workflow_id, anchor_date)
    binding = hala_finance_market_data_workflow_binding_for_workflow(schedule.workflow_id)
    catalog_entries = hala_finance_market_data_catalog_entries_for_workflow(schedule.workflow_id)
    profile = hala_finance_market_data_workflow_access_profile_find(workflow_id, role_id)
    resolved_role_id = profile.role_id if profile is not None else role_id
    decision_session_date = schedule.effective_session_date or anchor_date
    catalog_entry_ids = {entry.entry_id for entry in catalog_entries}
    access_decisions: list[MarketDataAccessDecision] = []
    diagnostics = list(schedule.diagnostics)

    if profile is None:
        diagnostics.append(
            _warning(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_MISSING",
                "no frozen workflow access profile matches the requested workflow and role",
                workflow_id=schedule.workflow_id,
                role_id=role_id,
            )
        )
    else:
        diagnostics.append(
            _info(
                profile.diagnostic_code,
                "workflow access profile is frozen for the requested role",
                profile_id=profile.profile_id,
                workflow_id=profile.workflow_id,
                role_id=profile.role_id,
                request_count=len(profile.requests),
            )
        )

    requests = profile.requests if profile is not None else ()
    for request in requests:
        catalog_entry = hala_finance_market_data_catalog_entry_find(request.entry_id)
        resolved_entry_id = catalog_entry.entry_id if catalog_entry is not None else request.entry_id
        if schedule.effective_session_date is None:
            access_decisions.append(
                _market_data_access_denied(
                    resolved_entry_id,
                    resolved_role_id,
                    request.purpose,
                    decision_session_date,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_MISSING",
                    "workflow asset bundle could not authorize access because the trading calendar did not resolve a session",
                    workflow_id=schedule.workflow_id,
                    anchor_date=anchor_date,
                )
            )
            continue
        if catalog_entry is None:
            access_decisions.append(
                _market_data_access_denied(
                    request.entry_id,
                    resolved_role_id,
                    request.purpose,
                    decision_session_date,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_ENTRY_NOT_FOUND",
                    "workflow asset bundle references a catalog entry that does not exist",
                    workflow_id=schedule.workflow_id,
                )
            )
            continue
        if catalog_entry.entry_id not in catalog_entry_ids:
            access_decisions.append(
                _market_data_access_denied(
                    catalog_entry.entry_id,
                    resolved_role_id,
                    request.purpose,
                    decision_session_date,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_ENTRY_NOT_BOUND",
                    "workflow asset bundle request is outside the frozen catalog coverage for this workflow",
                    workflow_id=schedule.workflow_id,
                )
            )
            continue
        access_decisions.append(
            hala_finance_market_data_request_access(
                catalog_entry.entry_id,
                resolved_role_id,
                request.purpose,
                decision_session_date,
            )
        )

    served_assets = binding.served_assets if binding is not None else ()
    factor_library = None
    if "factor_library" in served_assets:
        factor_library = hala_finance_market_data_factor_library_asset()
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_LIBRARY_RESOLVED",
                "workflow asset bundle resolved the factor library for the requested workflow session",
                workflow_id=schedule.workflow_id,
                effective_session_date=schedule.effective_session_date,
                factor_set_id=factor_library.factor_set_id,
                factor_count=len(factor_library.factors),
            )
        )
    yield_curve_version = None
    if "yield_curve_panel_warehouse" in served_assets and schedule.effective_session_date is not None:
        yield_curve_version = hala_finance_market_data_yield_curve_panel_version_on_or_before(
            schedule.effective_session_date
        )
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_CURVE_VERSION_RESOLVED",
                "workflow asset bundle resolved the yield curve panel version for the effective session",
                workflow_id=schedule.workflow_id,
                effective_session_date=schedule.effective_session_date,
                version_id=yield_curve_version.version_id if yield_curve_version is not None else None,
            )
        )

    factor_exposure_report = None
    if "factor_exposure_report" in served_assets and schedule.effective_session_date is not None:
        factor_exposure_report = hala_finance_market_data_factor_exposure_report_on_or_before(
            schedule.effective_session_date
        )
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_REPORT_RESOLVED",
                "workflow asset bundle resolved the factor exposure report for the effective session",
                workflow_id=schedule.workflow_id,
                effective_session_date=schedule.effective_session_date,
                report_id=factor_exposure_report.report_id if factor_exposure_report is not None else None,
            )
        )
    factor_library_exposure_bundle = None
    if factor_library is not None and factor_exposure_report is not None:
        factor_library_exposure_bundle = _factor_library_exposure_bundle_from_assets(
            factor_library,
            factor_exposure_report,
        )
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_BUNDLE_RESOLVED",
                "workflow session asset bundle promoted factor assets into the reusable factor bundle",
                workflow_id=schedule.workflow_id,
                effective_session_date=schedule.effective_session_date,
                factor_count=factor_library_exposure_bundle.factor_exposure_report_summary.factor_count,
                watch_factor_count=factor_library_exposure_bundle.factor_exposure_report_summary.watch_factor_count,
            )
        )

    authorized_entry_ids = tuple(
        decision.requested_entry_id for decision in access_decisions if decision.authorized
    )
    denied_entry_ids = tuple(
        decision.requested_entry_id for decision in access_decisions if not decision.authorized
    )

    if access_decisions and not denied_entry_ids:
        diagnostics.append(
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_READY",
                "workflow session asset bundle resolved schedule, permissions, and concrete assets for the requested role",
                workflow_id=schedule.workflow_id,
                role_id=resolved_role_id,
                effective_session_date=schedule.effective_session_date,
                authorized_entry_count=len(authorized_entry_ids),
                catalog_entry_count=len(catalog_entries),
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_PARTIAL",
                "workflow session asset bundle resolved only a partial workflow surface",
                workflow_id=schedule.workflow_id,
                role_id=resolved_role_id,
                effective_session_date=schedule.effective_session_date,
                authorized_entry_count=len(authorized_entry_ids),
                denied_entry_count=len(denied_entry_ids),
            )
        )

    return MarketDataWorkflowSessionAssetBundle(
        bundle_id=(
            "workflow_session_asset_bundle."
            f"{_normalize_market_data_token(schedule.workflow_id)}."
            f"{_normalize_market_data_token(resolved_role_id)}."
            f"{schedule.effective_session_date or anchor_date}"
        ),
        asset_path=_market_data_workflow_session_asset_bundle_path(
            schedule.workflow_id,
            resolved_role_id,
            schedule.effective_session_date,
        ),
        workflow_id=schedule.workflow_id,
        role_id=resolved_role_id,
        anchor_date=anchor_date,
        effective_session_date=schedule.effective_session_date,
        schedule=schedule,
        catalog_entries=catalog_entries,
        access_profile=profile,
        access_decisions=tuple(access_decisions),
        authorized_entry_ids=authorized_entry_ids,
        denied_entry_ids=denied_entry_ids,
        served_assets=served_assets,
        factor_library=factor_library,
        yield_curve_version=yield_curve_version,
        factor_exposure_report=factor_exposure_report,
        factor_library_exposure_bundle=factor_library_exposure_bundle,
        diagnostics=tuple(diagnostics),
    )


def hala_finance_market_data_workflow_session_asset_bundle_json(
    workflow_id: str,
    role_id: str,
    anchor_date: str,
) -> str:
    return json.dumps(
        hala_finance_market_data_workflow_session_asset_bundle(
            workflow_id,
            role_id,
            anchor_date,
        ).to_dict(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_workflow_session_bundle_archive(
    anchor_date: str = _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
) -> MarketDataWorkflowSessionBundleArchive:
    bundles = tuple(
        hala_finance_market_data_workflow_session_asset_bundle(
            profile.workflow_id,
            profile.role_id,
            anchor_date,
        )
        for profile in hala_finance_market_data_workflow_access_profiles()
    )
    covered_workflows = tuple(
        dict.fromkeys(
            bundle.workflow_id for bundle in bundles if bundle.effective_session_date is not None
        )
    )
    uncovered_workflows = tuple(
        workflow_id
        for workflow_id in _MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS
        if workflow_id not in covered_workflows
    )
    workflow_ids = tuple(dict.fromkeys(bundle.workflow_id for bundle in bundles))
    role_ids = tuple(dict.fromkeys(bundle.role_id for bundle in bundles))
    effective_session_dates = tuple(
        dict.fromkeys(bundle.effective_session_date or anchor_date for bundle in bundles)
    )
    workspace_targets = tuple(
        dict.fromkeys(bundle.schedule.workspace_target for bundle in bundles)
    )
    served_assets = tuple(
        dict.fromkeys(
            asset_id
            for bundle in bundles
            for asset_id in bundle.served_assets
        )
    )
    authorized_entry_count = sum(len(bundle.authorized_entry_ids) for bundle in bundles)
    denied_entry_count = sum(len(bundle.denied_entry_ids) for bundle in bundles)
    coverage_ratio = _market_data_coverage_ratio(
        covered_workflows,
        _MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS,
    )
    diagnostics: Tuple[DiagnosticRecord, ...]
    if coverage_ratio >= 1.0 and denied_entry_count == 0:
        diagnostics = (
            _info(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ARCHIVE_READY",
                "workflow session archive freezes real workflow bundles for every public foundation lane",
                anchor_date=anchor_date,
                bundle_count=len(bundles),
                coverage_ratio=coverage_ratio,
                authorized_entry_count=authorized_entry_count,
            ),
        )
    else:
        diagnostics = (
            _warning(
                "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ARCHIVE_PARTIAL",
                "workflow session archive is missing one or more public workflow bundles or contains denied entries",
                anchor_date=anchor_date,
                bundle_count=len(bundles),
                coverage_ratio=coverage_ratio,
                denied_entry_count=denied_entry_count,
            ),
        )
    return MarketDataWorkflowSessionBundleArchive(
        asset_id="workflow_session_bundle_archive",
        asset_path=_MARKET_DATA_WORKFLOW_SESSION_BUNDLE_ARCHIVE_ASSET,
        anchor_date=anchor_date,
        public_workflows=_MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS,
        covered_workflows=covered_workflows,
        uncovered_workflows=uncovered_workflows,
        coverage_ratio=coverage_ratio,
        bundle_count=len(bundles),
        workflow_ids=workflow_ids,
        role_ids=role_ids,
        effective_session_dates=effective_session_dates,
        workspace_targets=workspace_targets,
        served_assets=served_assets,
        authorized_entry_count=authorized_entry_count,
        denied_entry_count=denied_entry_count,
        bundles=bundles,
        diagnostics=diagnostics,
    )


def hala_finance_market_data_workflow_session_bundle_archive_find(
    workflow_id: str,
    role_id: str,
    anchor_date: str = _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
) -> Optional[MarketDataWorkflowSessionAssetBundle]:
    normalized_workflow_id = _normalize_market_data_token(workflow_id)
    normalized_role_id = _normalize_market_data_token(role_id)
    for bundle in hala_finance_market_data_workflow_session_bundle_archive(anchor_date).bundles:
        if (
            _normalize_market_data_token(bundle.workflow_id) == normalized_workflow_id
            and _normalize_market_data_token(bundle.role_id) == normalized_role_id
        ):
            return bundle
    return None


def hala_finance_market_data_workflow_session_bundle_archive_json(
    anchor_date: str = _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
) -> str:
    return json.dumps(
        hala_finance_market_data_workflow_session_bundle_archive(anchor_date).to_dict(),
        ensure_ascii=True,
        indent=2,
    )


_MISSING_VALUE_REPAIR_FIELDS = (
    "last_price",
    "spread_bps",
    "volume_ratio_5m",
    "microprice_bias",
)

_MISSING_VALUE_REPAIR_DEFAULT_BASELINES = {
    "last_price": 100.0,
    "spread_bps": 6.0,
    "volume_ratio_5m": 1.0,
    "microprice_bias": 0.0,
}

_OUTLIER_CLIPPING_MAD_MULTIPLIER = 6.0

_OUTLIER_CLIPPING_MIN_SCALES = {
    "last_price": 0.5,
    "spread_bps": 0.25,
    "volume_ratio_5m": 0.05,
    "microprice_bias": 0.02,
}


def hala_finance_market_data_missing_value_repair_policies() -> Tuple[MarketDataMissingValueRepairPolicy, ...]:
    return (
        MarketDataMissingValueRepairPolicy(
            "last_price",
            "forward_fill_same_session",
            "backward_fill_same_session_then_global_mean",
            "global_mean",
            "session_and_instrument",
            "HALA_FINANCE_MARKET_DATA_REPAIR_LAST_PRICE_POLICY_READY",
        ),
        MarketDataMissingValueRepairPolicy(
            "spread_bps",
            "forward_fill_same_session",
            "backward_fill_same_session_then_global_mean",
            "global_mean",
            "session_and_instrument",
            "HALA_FINANCE_MARKET_DATA_REPAIR_SPREAD_POLICY_READY",
        ),
        MarketDataMissingValueRepairPolicy(
            "volume_ratio_5m",
            "forward_fill_same_session",
            "backward_fill_same_session_then_global_mean",
            "global_mean",
            "session_and_instrument",
            "HALA_FINANCE_MARKET_DATA_REPAIR_VOLUME_POLICY_READY",
        ),
        MarketDataMissingValueRepairPolicy(
            "microprice_bias",
            "forward_fill_same_session",
            "backward_fill_same_session_then_global_mean",
            "global_mean",
            "session_and_instrument",
            "HALA_FINANCE_MARKET_DATA_REPAIR_MICROPRICE_POLICY_READY",
        ),
    )


def hala_finance_market_data_permissioned_tick_feature_sample() -> Tuple[PermissionedTickFeatureRow, ...]:
    return (
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260319_093000",
            "2026-03-19",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            None,
            7.2,
            None,
            -0.03,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260319_093500",
            "2026-03-19",
            "09:35:00",
            "600000.SH",
            "research_restricted",
            101.24,
            None,
            1.08,
            None,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260319_094000",
            "2026-03-19",
            "09:40:00",
            "600000.SH",
            "research_restricted",
            101.31,
            6.8,
            1.12,
            0.04,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260319_094500",
            "2026-03-19",
            "09:45:00",
            "600000.SH",
            "research_restricted",
            None,
            6.5,
            1.05,
            0.02,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260320_093000",
            "2026-03-20",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            101.52,
            6.4,
            None,
            None,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260320_093500",
            "2026-03-20",
            "09:35:00",
            "600000.SH",
            "research_restricted",
            101.48,
            None,
            0.94,
            -0.01,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260320_094000",
            "2026-03-20",
            "09:40:00",
            "600000.SH",
            "research_restricted",
            None,
            6.1,
            0.97,
            0.03,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260320_094500",
            "2026-03-20",
            "09:45:00",
            "600000.SH",
            "research_restricted",
            101.63,
            6.0,
            1.03,
            0.01,
        ),
        PermissionedTickFeatureRow(
            "tick_feature_cn_a_20260323_093000",
            "2026-03-23",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            None,
            None,
            None,
            None,
        ),
    )


def _missing_value_repair_group_matches(
    left: PermissionedTickFeatureRow,
    right: PermissionedTickFeatureRow,
) -> bool:
    return (
        left.session_date == right.session_date
        and left.instrument_id == right.instrument_id
        and left.permission_scope == right.permission_scope
    )


def _missing_value_repair_find_neighbor(
    rows: Tuple[PermissionedTickFeatureRow, ...],
    index: int,
    field_name: str,
    direction: int,
) -> Optional[float]:
    reference = rows[index]
    cursor = index + direction
    while 0 <= cursor < len(rows):
        candidate = rows[cursor]
        if not _missing_value_repair_group_matches(reference, candidate):
            break
        value = getattr(candidate, field_name)
        if value is not None:
            return float(value)
        cursor += direction
    return None


def _missing_value_repair_global_means(
    rows: Tuple[PermissionedTickFeatureRow, ...],
) -> Dict[str, float]:
    sums = {field_name: 0.0 for field_name in _MISSING_VALUE_REPAIR_FIELDS}
    counts = {field_name: 0 for field_name in _MISSING_VALUE_REPAIR_FIELDS}

    for row in rows:
        for field_name in _MISSING_VALUE_REPAIR_FIELDS:
            value = getattr(row, field_name)
            if value is None:
                continue
            sums[field_name] += float(value)
            counts[field_name] += 1

    means: Dict[str, float] = {}
    for field_name in _MISSING_VALUE_REPAIR_FIELDS:
        if counts[field_name] != 0:
            means[field_name] = sums[field_name] / float(counts[field_name])
        else:
            means[field_name] = _MISSING_VALUE_REPAIR_DEFAULT_BASELINES[field_name]
    return means


def hala_finance_market_data_missing_value_repair(
    rows: Sequence[PermissionedTickFeatureRow],
) -> MarketDataMissingValueRepairResult:
    input_rows = tuple(rows)
    if not input_rows:
        return MarketDataMissingValueRepairResult(
            repaired_rows=(),
            summary=MarketDataMissingValueRepairSummary(
                lane_id="missing_value_repair_evaluation_lane",
                acceptance_case_id="permissioned_tick_to_feature_pipeline",
                sample_asset="public_samples/permissioned_tick_to_feature_pipeline",
                row_count=0,
                field_count=0,
                missing_before_count=0,
                repaired_count=0,
                unresolved_count=0,
                forward_fill_count=0,
                backward_fill_count=0,
                baseline_fill_count=0,
                repaired_ratio=1.0,
                unresolved_ratio=0.0,
                primary_strategy="forward_fill_same_session",
                fallback_strategy="backward_fill_same_session_then_global_mean",
                diagnostic_code="HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_EMPTY",
            ),
        )

    repaired_rows = list(input_rows)
    global_means = _missing_value_repair_global_means(input_rows)
    missing_before_count = 0
    repaired_count = 0
    unresolved_count = 0
    forward_fill_count = 0
    backward_fill_count = 0
    baseline_fill_count = 0

    for index, row in enumerate(input_rows):
        repaired_row = row
        for field_name in _MISSING_VALUE_REPAIR_FIELDS:
            if getattr(row, field_name) is not None:
                continue
            missing_before_count += 1

            fill_value = _missing_value_repair_find_neighbor(input_rows, index, field_name, -1)
            if fill_value is not None:
                forward_fill_count += 1
            else:
                fill_value = _missing_value_repair_find_neighbor(input_rows, index, field_name, 1)
                if fill_value is not None:
                    backward_fill_count += 1
                else:
                    fill_value = global_means.get(field_name)
                    if fill_value is not None:
                        baseline_fill_count += 1

            if fill_value is None:
                unresolved_count += 1
                continue

            repaired_count += 1
            repaired_row = replace(repaired_row, **{field_name: float(fill_value)})
        repaired_rows[index] = repaired_row

    diagnostic_code = "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY"
    if unresolved_count != 0:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_PARTIAL"

    return MarketDataMissingValueRepairResult(
        repaired_rows=tuple(repaired_rows),
        summary=MarketDataMissingValueRepairSummary(
            lane_id="missing_value_repair_evaluation_lane",
            acceptance_case_id="permissioned_tick_to_feature_pipeline",
            sample_asset="public_samples/permissioned_tick_to_feature_pipeline",
            row_count=len(input_rows),
            field_count=len(input_rows) * len(_MISSING_VALUE_REPAIR_FIELDS),
            missing_before_count=missing_before_count,
            repaired_count=repaired_count,
            unresolved_count=unresolved_count,
            forward_fill_count=forward_fill_count,
            backward_fill_count=backward_fill_count,
            baseline_fill_count=baseline_fill_count,
            repaired_ratio=(repaired_count / float(missing_before_count)) if missing_before_count else 1.0,
            unresolved_ratio=(unresolved_count / float(missing_before_count)) if missing_before_count else 0.0,
            primary_strategy="forward_fill_same_session",
            fallback_strategy="backward_fill_same_session_then_global_mean",
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_missing_value_repair_sample() -> MarketDataMissingValueRepairResult:
    return hala_finance_market_data_missing_value_repair(
        hala_finance_market_data_permissioned_tick_feature_sample()
    )


def hala_finance_market_data_outlier_clipping_policies() -> Tuple[MarketDataOutlierClippingPolicy, ...]:
    return (
        MarketDataOutlierClippingPolicy(
            "last_price",
            "median_absolute_deviation",
            "winsorize_to_lower_bound",
            "winsorize_to_upper_bound",
            _OUTLIER_CLIPPING_MAD_MULTIPLIER,
            _OUTLIER_CLIPPING_MIN_SCALES["last_price"],
            "HALA_FINANCE_MARKET_DATA_OUTLIER_LAST_PRICE_POLICY_READY",
        ),
        MarketDataOutlierClippingPolicy(
            "spread_bps",
            "median_absolute_deviation",
            "winsorize_to_lower_bound",
            "winsorize_to_upper_bound",
            _OUTLIER_CLIPPING_MAD_MULTIPLIER,
            _OUTLIER_CLIPPING_MIN_SCALES["spread_bps"],
            "HALA_FINANCE_MARKET_DATA_OUTLIER_SPREAD_POLICY_READY",
        ),
        MarketDataOutlierClippingPolicy(
            "volume_ratio_5m",
            "median_absolute_deviation",
            "winsorize_to_lower_bound",
            "winsorize_to_upper_bound",
            _OUTLIER_CLIPPING_MAD_MULTIPLIER,
            _OUTLIER_CLIPPING_MIN_SCALES["volume_ratio_5m"],
            "HALA_FINANCE_MARKET_DATA_OUTLIER_VOLUME_POLICY_READY",
        ),
        MarketDataOutlierClippingPolicy(
            "microprice_bias",
            "median_absolute_deviation",
            "winsorize_to_lower_bound",
            "winsorize_to_upper_bound",
            _OUTLIER_CLIPPING_MAD_MULTIPLIER,
            _OUTLIER_CLIPPING_MIN_SCALES["microprice_bias"],
            "HALA_FINANCE_MARKET_DATA_OUTLIER_MICROPRICE_POLICY_READY",
        ),
    )


def _outlier_clipping_median(values: Sequence[float]) -> Optional[float]:
    ordered = sorted(float(value) for value in values)
    count = len(ordered)
    if count == 0:
        return None
    midpoint = count // 2
    if (count % 2) != 0:
        return float(ordered[midpoint])
    return float((ordered[midpoint - 1] + ordered[midpoint]) * 0.5)


def _outlier_clipping_bounds(
    rows: Sequence[PermissionedTickFeatureRow],
    field_name: str,
) -> Optional[Tuple[float, float]]:
    values = [
        float(value)
        for value in (getattr(row, field_name) for row in rows)
        if value is not None
    ]
    median = _outlier_clipping_median(values)
    if median is None:
        return None

    mad = _outlier_clipping_median(abs(value - median) for value in values)
    if mad is None:
        return None

    scale = max(1.4826 * mad, _OUTLIER_CLIPPING_MIN_SCALES[field_name])
    lower = median - (_OUTLIER_CLIPPING_MAD_MULTIPLIER * scale)
    upper = median + (_OUTLIER_CLIPPING_MAD_MULTIPLIER * scale)
    if field_name != "microprice_bias":
        lower = max(0.0, lower)
    return float(lower), float(upper)


def hala_finance_market_data_outlier_clipping(
    rows: Sequence[PermissionedTickFeatureRow],
) -> MarketDataOutlierClippingResult:
    input_rows = tuple(rows)
    if not input_rows:
        return MarketDataOutlierClippingResult(
            clipped_rows=(),
            summary=MarketDataOutlierClippingSummary(
                lane_id="outlier_clipping_evaluation_lane",
                acceptance_case_id="permissioned_tick_to_feature_pipeline",
                sample_asset="public_samples/permissioned_tick_to_feature_pipeline",
                row_count=0,
                field_count=0,
                clipped_count=0,
                lower_clipped_count=0,
                upper_clipped_count=0,
                unchanged_count=0,
                clipped_ratio=0.0,
                detector="median_absolute_deviation",
                fallback_scale_policy="scaled_mad_with_min_scale_floor",
                diagnostic_code="HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_EMPTY",
            ),
        )

    field_bounds = {
        field_name: _outlier_clipping_bounds(input_rows, field_name)
        for field_name in _MISSING_VALUE_REPAIR_FIELDS
    }

    clipped_rows = list(input_rows)
    observed_field_count = 0
    clipped_count = 0
    lower_clipped_count = 0
    upper_clipped_count = 0

    for index, row in enumerate(input_rows):
        clipped_row = row
        for field_name in _MISSING_VALUE_REPAIR_FIELDS:
            value = getattr(row, field_name)
            bounds = field_bounds[field_name]
            if value is None or bounds is None:
                continue

            observed_field_count += 1
            lower, upper = bounds
            clipped_value = float(value)
            if clipped_value < lower:
                clipped_value = float(lower)
                clipped_count += 1
                lower_clipped_count += 1
            elif clipped_value > upper:
                clipped_value = float(upper)
                clipped_count += 1
                upper_clipped_count += 1
            else:
                continue

            clipped_row = replace(clipped_row, **{field_name: clipped_value})
        clipped_rows[index] = clipped_row

    unchanged_count = observed_field_count - clipped_count
    if observed_field_count == 0:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_OBSERVATIONS"
    elif clipped_count == 0:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_CHANGES"
    else:
        diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY"

    return MarketDataOutlierClippingResult(
        clipped_rows=tuple(clipped_rows),
        summary=MarketDataOutlierClippingSummary(
            lane_id="outlier_clipping_evaluation_lane",
            acceptance_case_id="permissioned_tick_to_feature_pipeline",
            sample_asset="public_samples/permissioned_tick_to_feature_pipeline",
            row_count=len(input_rows),
            field_count=observed_field_count,
            clipped_count=clipped_count,
            lower_clipped_count=lower_clipped_count,
            upper_clipped_count=upper_clipped_count,
            unchanged_count=unchanged_count,
            clipped_ratio=(clipped_count / float(observed_field_count)) if observed_field_count else 0.0,
            detector="median_absolute_deviation",
            fallback_scale_policy="scaled_mad_with_min_scale_floor",
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_outlier_clipping_input_sample() -> Tuple[PermissionedTickFeatureRow, ...]:
    sample_rows = list(hala_finance_market_data_missing_value_repair_sample().repaired_rows)
    sample_rows[4] = replace(sample_rows[4], last_price=148.0)
    sample_rows[5] = replace(sample_rows[5], spread_bps=28.0)
    sample_rows[6] = replace(sample_rows[6], volume_ratio_5m=3.6)
    sample_rows[8] = replace(sample_rows[8], microprice_bias=-0.72)
    return tuple(sample_rows)


def hala_finance_market_data_outlier_clipping_sample() -> MarketDataOutlierClippingResult:
    return hala_finance_market_data_outlier_clipping(
        hala_finance_market_data_outlier_clipping_input_sample()
    )


def hala_finance_market_data_corporate_action_events() -> Tuple[MarketDataCorporateActionEvent, ...]:
    return (
        MarketDataCorporateActionEvent(
            "event_split_600000sh_20260318",
            "600000.SH",
            "2026-03-18",
            "split",
            2.0,
            1.0,
            0.0,
            "CNY",
            "2026-03-17",
            25.80,
            "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_SPLIT_READY",
        ),
        MarketDataCorporateActionEvent(
            "event_cash_dividend_600000sh_20260320",
            "600000.SH",
            "2026-03-20",
            "cash_dividend",
            1.0,
            1.0,
            0.32,
            "CNY",
            "2026-03-19",
            12.80,
            "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_DIVIDEND_READY",
        ),
    )


def hala_finance_market_data_corporate_action_event_find(
    event_id: str,
) -> Optional[MarketDataCorporateActionEvent]:
    for event in hala_finance_market_data_corporate_action_events():
        if event.event_id == event_id:
            return event
    return None


def hala_finance_market_data_corporate_action_price_sample() -> Tuple[MarketDataCorporateActionPriceRow, ...]:
    return (
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260316", "2026-03-16", "600000.SH", 25.30, 1200000.0),
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260317", "2026-03-17", "600000.SH", 25.80, 1180000.0),
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260318", "2026-03-18", "600000.SH", 12.72, 2410000.0),
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260319", "2026-03-19", "600000.SH", 12.80, 2480000.0),
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260320", "2026-03-20", "600000.SH", 12.48, 2520000.0),
        MarketDataCorporateActionPriceRow("corp_action_600000sh_20260323", "2026-03-23", "600000.SH", 12.66, 2395000.0),
    )


def hala_finance_market_data_corporate_action_adjusted_reference_sample(
) -> Tuple[MarketDataCorporateActionAdjustedRow, ...]:
    return (
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260316",
            "2026-03-16",
            "600000.SH",
            25.30,
            12.33375,
            1200000.0,
            2400000.0,
            0.4875,
            2.0,
            2,
        ),
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260317",
            "2026-03-17",
            "600000.SH",
            25.80,
            12.5775,
            1180000.0,
            2360000.0,
            0.4875,
            2.0,
            2,
        ),
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260318",
            "2026-03-18",
            "600000.SH",
            12.72,
            12.402,
            2410000.0,
            2410000.0,
            0.975,
            1.0,
            1,
        ),
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260319",
            "2026-03-19",
            "600000.SH",
            12.80,
            12.48,
            2480000.0,
            2480000.0,
            0.975,
            1.0,
            1,
        ),
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260320",
            "2026-03-20",
            "600000.SH",
            12.48,
            12.48,
            2520000.0,
            2520000.0,
            1.0,
            1.0,
            0,
        ),
        MarketDataCorporateActionAdjustedRow(
            "corp_action_600000sh_20260323",
            "2026-03-23",
            "600000.SH",
            12.66,
            12.66,
            2395000.0,
            2395000.0,
            1.0,
            1.0,
            0,
        ),
    )


def hala_finance_market_data_corporate_action_adjustment(
    raw_rows: Sequence[MarketDataCorporateActionPriceRow],
    events: Sequence[MarketDataCorporateActionEvent],
) -> MarketDataCorporateActionAdjustmentResult:
    if not raw_rows:
        return MarketDataCorporateActionAdjustmentResult(
            adjusted_rows=(),
            summary=MarketDataCorporateActionAdjustmentSummary(
                lane_id="corporate_action_adjustment_benchmark_lane",
                acceptance_case_id="corporate_action_adjustment_benchmark",
                sample_asset="internal_samples/corporate_action_adjustment_benchmark",
                event_count=len(events),
                raw_row_count=0,
                adjusted_row_count=0,
                split_event_count=0,
                cash_dividend_event_count=0,
                rows_with_adjustments=0,
                max_applied_event_count=0,
                min_cumulative_price_factor=1.0,
                max_cumulative_price_factor=1.0,
                min_cumulative_volume_factor=1.0,
                max_cumulative_volume_factor=1.0,
                diagnostic_code="HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_EMPTY",
            ),
        )

    split_event_count = 0
    cash_dividend_event_count = 0
    adjusted_rows = []
    rows_with_adjustments = 0
    max_applied_event_count = 0
    min_price_factor = 1.0
    max_price_factor = 1.0
    min_volume_factor = 1.0
    max_volume_factor = 1.0

    for event in events:
        if event.action_type == "split":
            split_event_count += 1
        elif event.action_type == "cash_dividend":
            cash_dividend_event_count += 1
        else:
            raise ValueError(f"unsupported corporate action type: {event.action_type}")

    for row in raw_rows:
        cumulative_price_factor = 1.0
        cumulative_volume_factor = 1.0
        applied_event_count = 0

        for event in events:
            if row.instrument_id != event.instrument_id or row.session_date >= event.ex_date:
                continue
            price_factor, volume_factor = event.price_and_volume_factors()
            cumulative_price_factor *= price_factor
            cumulative_volume_factor *= volume_factor
            applied_event_count += 1

        adjusted_rows.append(
            MarketDataCorporateActionAdjustedRow(
                row_id=row.row_id,
                session_date=row.session_date,
                instrument_id=row.instrument_id,
                raw_close_price=row.close_price,
                adjusted_close_price=row.close_price * cumulative_price_factor,
                raw_volume=row.volume,
                adjusted_volume=row.volume * cumulative_volume_factor,
                cumulative_price_factor=cumulative_price_factor,
                cumulative_volume_factor=cumulative_volume_factor,
                applied_event_count=applied_event_count,
            )
        )

        if applied_event_count:
            rows_with_adjustments += 1
        max_applied_event_count = max(max_applied_event_count, applied_event_count)
        min_price_factor = min(min_price_factor, cumulative_price_factor)
        max_price_factor = max(max_price_factor, cumulative_price_factor)
        min_volume_factor = min(min_volume_factor, cumulative_volume_factor)
        max_volume_factor = max(max_volume_factor, cumulative_volume_factor)

    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_NO_CHANGES"
        if rows_with_adjustments == 0
        else "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_READY"
    )
    return MarketDataCorporateActionAdjustmentResult(
        adjusted_rows=tuple(adjusted_rows),
        summary=MarketDataCorporateActionAdjustmentSummary(
            lane_id="corporate_action_adjustment_benchmark_lane",
            acceptance_case_id="corporate_action_adjustment_benchmark",
            sample_asset="internal_samples/corporate_action_adjustment_benchmark",
            event_count=len(events),
            raw_row_count=len(raw_rows),
            adjusted_row_count=len(adjusted_rows),
            split_event_count=split_event_count,
            cash_dividend_event_count=cash_dividend_event_count,
            rows_with_adjustments=rows_with_adjustments,
            max_applied_event_count=max_applied_event_count,
            min_cumulative_price_factor=min_price_factor,
            max_cumulative_price_factor=max_price_factor,
            min_cumulative_volume_factor=min_volume_factor,
            max_cumulative_volume_factor=max_volume_factor,
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_corporate_action_adjusted_sample() -> MarketDataCorporateActionAdjustmentResult:
    result = hala_finance_market_data_corporate_action_adjustment(
        hala_finance_market_data_corporate_action_price_sample(),
        hala_finance_market_data_corporate_action_events(),
    )
    reference = hala_finance_market_data_corporate_action_adjusted_reference_sample()
    benchmark_ready = len(result.adjusted_rows) == len(reference) and all(
        actual.applied_event_count == expected.applied_event_count
        and abs(actual.adjusted_close_price - expected.adjusted_close_price) <= 1.0e-9
        and abs(actual.adjusted_volume - expected.adjusted_volume) <= 1.0e-6
        and abs(actual.cumulative_price_factor - expected.cumulative_price_factor) <= 1.0e-12
        and abs(actual.cumulative_volume_factor - expected.cumulative_volume_factor) <= 1.0e-12
        for actual, expected in zip(result.adjusted_rows, reference)
    )
    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY"
        if benchmark_ready
        else "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_MISMATCH"
    )
    return MarketDataCorporateActionAdjustmentResult(
        adjusted_rows=result.adjusted_rows,
        summary=replace(result.summary, diagnostic_code=diagnostic_code),
    )


def hala_finance_market_data_corporate_action_adjustment_benchmark_snapshot() -> Dict[str, Any]:
    result = hala_finance_market_data_corporate_action_adjusted_sample()
    return {
        "asset_id": "corporate_action_adjustment_benchmark",
        "asset_path": "internal_samples/corporate_action_adjustment_benchmark",
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "diagnostics_asset": "internal_samples/corporate_action_adjustment_benchmark/diagnostics",
        "events": [event.to_dict() for event in hala_finance_market_data_corporate_action_events()],
        "raw_rows": [row.to_dict() for row in hala_finance_market_data_corporate_action_price_sample()],
        "adjusted_reference_rows": [
            row.to_dict() for row in hala_finance_market_data_corporate_action_adjusted_reference_sample()
        ],
        "adjusted_rows": [row.to_dict() for row in result.adjusted_rows],
        "summary": result.summary.to_dict(),
    }


def hala_finance_market_data_corporate_action_adjustment_benchmark_json() -> str:
    return json.dumps(
        hala_finance_market_data_corporate_action_adjustment_benchmark_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_volatility_surface_nodes() -> Tuple[MarketDataVolatilitySurfaceNode, ...]:
    return (
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.25,
            0.90,
            0.220,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.25,
            1.00,
            0.210,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.25,
            1.10,
            0.200,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.50,
            0.90,
            0.230,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.50,
            1.00,
            0.220,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            0.50,
            1.10,
            0.210,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            1.00,
            0.90,
            0.250,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            1.00,
            1.00,
            0.240,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
        MarketDataVolatilitySurfaceNode(
            "cn_a_share_call_surface_20260320",
            "2026-03-20",
            "600000.SH",
            1.00,
            1.10,
            0.230,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
        ),
    )


def hala_finance_market_data_volatility_surface_query_sample() -> Tuple[MarketDataVolatilitySurfaceQuery, ...]:
    return (
        MarketDataVolatilitySurfaceQuery("surface_query_exact_atm_half_year", "cn_a_share_call_surface_20260320", 0.50, 1.00),
        MarketDataVolatilitySurfaceQuery("surface_query_linear_moneyness_mid", "cn_a_share_call_surface_20260320", 0.50, 0.95),
        MarketDataVolatilitySurfaceQuery("surface_query_linear_tenor_atm", "cn_a_share_call_surface_20260320", 0.75, 1.00),
        MarketDataVolatilitySurfaceQuery("surface_query_bilinear_left_skew", "cn_a_share_call_surface_20260320", 0.75, 0.95),
        MarketDataVolatilitySurfaceQuery("surface_query_bilinear_right_wing", "cn_a_share_call_surface_20260320", 0.375, 1.05),
    )


def hala_finance_market_data_volatility_surface_interpolated_reference_sample(
) -> Tuple[MarketDataVolatilitySurfaceInterpolatedRow, ...]:
    return (
        MarketDataVolatilitySurfaceInterpolatedRow(
            "surface_query_exact_atm_half_year",
            "cn_a_share_call_surface_20260320",
            0.50,
            1.00,
            0.220,
            0.50,
            0.50,
            1.00,
            1.00,
            "exact_match",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
        MarketDataVolatilitySurfaceInterpolatedRow(
            "surface_query_linear_moneyness_mid",
            "cn_a_share_call_surface_20260320",
            0.50,
            0.95,
            0.225,
            0.50,
            0.50,
            0.90,
            1.00,
            "linear_moneyness",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
        MarketDataVolatilitySurfaceInterpolatedRow(
            "surface_query_linear_tenor_atm",
            "cn_a_share_call_surface_20260320",
            0.75,
            1.00,
            0.230,
            0.50,
            1.00,
            1.00,
            1.00,
            "linear_tenor",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
        MarketDataVolatilitySurfaceInterpolatedRow(
            "surface_query_bilinear_left_skew",
            "cn_a_share_call_surface_20260320",
            0.75,
            0.95,
            0.235,
            0.50,
            1.00,
            0.90,
            1.00,
            "bilinear",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
        MarketDataVolatilitySurfaceInterpolatedRow(
            "surface_query_bilinear_right_wing",
            "cn_a_share_call_surface_20260320",
            0.375,
            1.05,
            0.210,
            0.25,
            0.50,
            1.00,
            1.10,
            "bilinear",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
    )


def _volatility_surface_bucket_bounds(values: Sequence[float], target: float, label: str) -> Tuple[float, float]:
    lower = None
    upper = None
    for value in values:
        if value <= target and (lower is None or value > lower):
            lower = float(value)
        if value >= target and (upper is None or value < upper):
            upper = float(value)
    if lower is None or upper is None:
        raise ValueError(f"query {label} is outside the interpolation domain")
    return float(lower), float(upper)


def _volatility_surface_node_lookup(
    nodes: Sequence[MarketDataVolatilitySurfaceNode],
) -> Dict[Tuple[str, float, float], MarketDataVolatilitySurfaceNode]:
    lookup: Dict[Tuple[str, float, float], MarketDataVolatilitySurfaceNode] = {}
    for node in nodes:
        if node.implied_vol <= 0.0:
            raise ValueError("volatility surface nodes require positive implied vol")
        key = (node.surface_id, float(node.tenor_years), float(node.moneyness))
        if key in lookup:
            raise ValueError("duplicate volatility surface node detected")
        lookup[key] = node
    return lookup


def hala_finance_market_data_volatility_surface_interpolation(
    nodes: Sequence[MarketDataVolatilitySurfaceNode],
    queries: Sequence[MarketDataVolatilitySurfaceQuery],
) -> MarketDataVolatilitySurfaceInterpolationResult:
    input_nodes = tuple(nodes)
    input_queries = tuple(queries)
    if not input_nodes:
        return MarketDataVolatilitySurfaceInterpolationResult(
            interpolated_rows=(),
            summary=MarketDataVolatilitySurfaceInterpolationSummary(
                lane_id="volatility_surface_interpolation_benchmark_lane",
                acceptance_case_id="volatility_surface_interpolation_benchmark",
                sample_asset="internal_samples/volatility_surface_interpolation_benchmark",
                node_count=0,
                query_count=len(input_queries),
                tenor_bucket_count=0,
                moneyness_bucket_count=0,
                exact_match_count=0,
                linear_tenor_count=0,
                linear_moneyness_count=0,
                bilinear_count=0,
                min_interpolated_vol=0.0,
                max_interpolated_vol=0.0,
                max_abs_error=0.0,
                max_relative_error=0.0,
                diagnostic_code="HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_EMPTY",
            ),
        )

    surface_ids = {node.surface_id for node in input_nodes}
    if len(surface_ids) != 1:
        raise ValueError("volatility surface interpolation expects a single surface_id per batch")

    surface_id = next(iter(surface_ids))
    node_lookup = _volatility_surface_node_lookup(input_nodes)
    tenors = tuple(sorted({float(node.tenor_years) for node in input_nodes}))
    moneyness_levels = tuple(sorted({float(node.moneyness) for node in input_nodes}))

    if not input_queries:
        return MarketDataVolatilitySurfaceInterpolationResult(
            interpolated_rows=(),
            summary=MarketDataVolatilitySurfaceInterpolationSummary(
                lane_id="volatility_surface_interpolation_benchmark_lane",
                acceptance_case_id="volatility_surface_interpolation_benchmark",
                sample_asset="internal_samples/volatility_surface_interpolation_benchmark",
                node_count=len(input_nodes),
                query_count=0,
                tenor_bucket_count=len(tenors),
                moneyness_bucket_count=len(moneyness_levels),
                exact_match_count=0,
                linear_tenor_count=0,
                linear_moneyness_count=0,
                bilinear_count=0,
                min_interpolated_vol=0.0,
                max_interpolated_vol=0.0,
                max_abs_error=0.0,
                max_relative_error=0.0,
                diagnostic_code="HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_NO_QUERIES",
            ),
        )

    exact_match_count = 0
    linear_tenor_count = 0
    linear_moneyness_count = 0
    bilinear_count = 0
    interpolated_rows = []
    min_interpolated_vol = float("inf")
    max_interpolated_vol = float("-inf")

    for query in input_queries:
        if query.surface_id != surface_id:
            raise ValueError("volatility surface query surface_id does not match the node surface_id")

        lower_tenor, upper_tenor = _volatility_surface_bucket_bounds(tenors, float(query.tenor_years), "tenor_years")
        lower_moneyness, upper_moneyness = _volatility_surface_bucket_bounds(
            moneyness_levels, float(query.moneyness), "moneyness"
        )
        lower_left = node_lookup.get((surface_id, lower_tenor, lower_moneyness))
        lower_right = node_lookup.get((surface_id, lower_tenor, upper_moneyness))
        upper_left = node_lookup.get((surface_id, upper_tenor, lower_moneyness))
        upper_right = node_lookup.get((surface_id, upper_tenor, upper_moneyness))
        if lower_left is None or lower_right is None or upper_left is None or upper_right is None:
            raise ValueError("volatility surface interpolation requires a complete rectangular cell")

        if _market_data_float_close(lower_tenor, upper_tenor, 1.0e-12) and _market_data_float_close(
            lower_moneyness, upper_moneyness, 1.0e-12
        ):
            interpolated_vol = lower_left.implied_vol
            interpolation_mode = "exact_match"
            exact_match_count += 1
        elif _market_data_float_close(lower_tenor, upper_tenor, 1.0e-12):
            weight = (float(query.moneyness) - lower_moneyness) / (upper_moneyness - lower_moneyness)
            interpolated_vol = lower_left.implied_vol + weight * (lower_right.implied_vol - lower_left.implied_vol)
            interpolation_mode = "linear_moneyness"
            linear_moneyness_count += 1
        elif _market_data_float_close(lower_moneyness, upper_moneyness, 1.0e-12):
            weight = (float(query.tenor_years) - lower_tenor) / (upper_tenor - lower_tenor)
            interpolated_vol = lower_left.implied_vol + weight * (upper_left.implied_vol - lower_left.implied_vol)
            interpolation_mode = "linear_tenor"
            linear_tenor_count += 1
        else:
            tenor_weight = (float(query.tenor_years) - lower_tenor) / (upper_tenor - lower_tenor)
            moneyness_weight = (float(query.moneyness) - lower_moneyness) / (upper_moneyness - lower_moneyness)
            interpolated_vol = (
                ((1.0 - tenor_weight) * (1.0 - moneyness_weight) * lower_left.implied_vol)
                + ((1.0 - tenor_weight) * moneyness_weight * lower_right.implied_vol)
                + (tenor_weight * (1.0 - moneyness_weight) * upper_left.implied_vol)
                + (tenor_weight * moneyness_weight * upper_right.implied_vol)
            )
            interpolation_mode = "bilinear"
            bilinear_count += 1

        min_interpolated_vol = min(min_interpolated_vol, float(interpolated_vol))
        max_interpolated_vol = max(max_interpolated_vol, float(interpolated_vol))
        interpolated_rows.append(
            MarketDataVolatilitySurfaceInterpolatedRow(
                query.query_id,
                query.surface_id,
                float(query.tenor_years),
                float(query.moneyness),
                float(interpolated_vol),
                lower_tenor,
                upper_tenor,
                lower_moneyness,
                upper_moneyness,
                interpolation_mode,
                "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
            )
        )

    return MarketDataVolatilitySurfaceInterpolationResult(
        interpolated_rows=tuple(interpolated_rows),
        summary=MarketDataVolatilitySurfaceInterpolationSummary(
            lane_id="volatility_surface_interpolation_benchmark_lane",
            acceptance_case_id="volatility_surface_interpolation_benchmark",
            sample_asset="internal_samples/volatility_surface_interpolation_benchmark",
            node_count=len(input_nodes),
            query_count=len(input_queries),
            tenor_bucket_count=len(tenors),
            moneyness_bucket_count=len(moneyness_levels),
            exact_match_count=exact_match_count,
            linear_tenor_count=linear_tenor_count,
            linear_moneyness_count=linear_moneyness_count,
            bilinear_count=bilinear_count,
            min_interpolated_vol=min_interpolated_vol,
            max_interpolated_vol=max_interpolated_vol,
            max_abs_error=0.0,
            max_relative_error=0.0,
            diagnostic_code="HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        ),
    )


def hala_finance_market_data_volatility_surface_interpolation_sample(
) -> MarketDataVolatilitySurfaceInterpolationResult:
    result = hala_finance_market_data_volatility_surface_interpolation(
        hala_finance_market_data_volatility_surface_nodes(),
        hala_finance_market_data_volatility_surface_query_sample(),
    )
    reference = hala_finance_market_data_volatility_surface_interpolated_reference_sample()
    max_abs_error = 0.0
    max_relative_error = 0.0
    benchmark_ready = len(result.interpolated_rows) == len(reference)

    for actual, expected in zip(result.interpolated_rows, reference):
        abs_error = abs(actual.interpolated_vol - expected.interpolated_vol)
        rel_error = abs_error / max(abs(expected.interpolated_vol), 1.0e-12)
        max_abs_error = max(max_abs_error, abs_error)
        max_relative_error = max(max_relative_error, rel_error)
        benchmark_ready = benchmark_ready and (
            actual.query_id == expected.query_id
            and actual.surface_id == expected.surface_id
            and actual.interpolation_mode == expected.interpolation_mode
            and _market_data_float_close(actual.tenor_years, expected.tenor_years, 1.0e-12)
            and _market_data_float_close(actual.moneyness, expected.moneyness, 1.0e-12)
            and _market_data_float_close(actual.interpolated_vol, expected.interpolated_vol, 1.0e-12)
            and _market_data_float_close(actual.lower_tenor_years, expected.lower_tenor_years, 1.0e-12)
            and _market_data_float_close(actual.upper_tenor_years, expected.upper_tenor_years, 1.0e-12)
            and _market_data_float_close(actual.lower_moneyness, expected.lower_moneyness, 1.0e-12)
            and _market_data_float_close(actual.upper_moneyness, expected.upper_moneyness, 1.0e-12)
        )

    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
        if benchmark_ready
        else "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_MISMATCH"
    )
    return MarketDataVolatilitySurfaceInterpolationResult(
        interpolated_rows=result.interpolated_rows,
        summary=replace(
            result.summary,
            max_abs_error=max_abs_error,
            max_relative_error=max_relative_error,
            diagnostic_code=diagnostic_code,
        ),
    )


def hala_finance_market_data_volatility_surface_interpolation_benchmark_snapshot() -> Dict[str, Any]:
    result = hala_finance_market_data_volatility_surface_interpolation_sample()
    return {
        "asset_id": "volatility_surface_interpolation_benchmark",
        "asset_path": "internal_samples/volatility_surface_interpolation_benchmark",
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "diagnostics_asset": "internal_samples/volatility_surface_interpolation_benchmark/diagnostics",
        "nodes": [node.to_dict() for node in hala_finance_market_data_volatility_surface_nodes()],
        "queries": [query.to_dict() for query in hala_finance_market_data_volatility_surface_query_sample()],
        "interpolated_reference_rows": [
            row.to_dict() for row in hala_finance_market_data_volatility_surface_interpolated_reference_sample()
        ],
        "interpolated_rows": [row.to_dict() for row in result.interpolated_rows],
        "summary": result.summary.to_dict(),
    }


def hala_finance_market_data_volatility_surface_interpolation_benchmark_json() -> str:
    return json.dumps(
        hala_finance_market_data_volatility_surface_interpolation_benchmark_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


_MONTE_CARLO_PRICING_GREEK_ORDER = ("delta", "gamma", "vega", "rho", "theta")
_MONTE_CARLO_PRICING_UINT64_MASK = (1 << 64) - 1
_MONTE_CARLO_PRICING_UINT53_SCALE = 1.0 / float(1 << 53)
_MONTE_CARLO_PRICING_MIN_UNIFORM = _MONTE_CARLO_PRICING_UINT53_SCALE


def _market_data_normal_cdf(x: float) -> float:
    return 0.5 * (1.0 + math.erf(x / math.sqrt(2.0)))


def _market_data_normal_pdf(x: float) -> float:
    return math.exp(-0.5 * x * x) / math.sqrt(2.0 * math.pi)


def _market_data_confidence_z_score(confidence_level: float) -> float:
    if _market_data_float_close(confidence_level, 0.90, 1.0e-12):
        return 1.6448536269514722
    if _market_data_float_close(confidence_level, 0.95, 1.0e-12):
        return 1.959963984540054
    if _market_data_float_close(confidence_level, 0.99, 1.0e-12):
        return 2.5758293035489004
    raise ValueError("unsupported Monte Carlo confidence_level")


def _market_data_black_scholes_call_price(
    spot: float,
    strike: float,
    rate: float,
    implied_vol: float,
    maturity_years: float,
) -> float:
    if maturity_years <= 0.0:
        return max(spot - strike, 0.0)
    if implied_vol <= 0.0:
        return max(spot - strike * math.exp(-rate * maturity_years), 0.0)
    sqrt_t = math.sqrt(maturity_years)
    d1 = (
        math.log(spot / strike) + (rate + 0.5 * implied_vol * implied_vol) * maturity_years
    ) / (implied_vol * sqrt_t)
    d2 = d1 - implied_vol * sqrt_t
    return spot * _market_data_normal_cdf(d1) - strike * math.exp(-rate * maturity_years) * _market_data_normal_cdf(d2)


def _market_data_black_scholes_call_greeks(
    spot: float,
    strike: float,
    rate: float,
    implied_vol: float,
    maturity_years: float,
) -> Dict[str, float]:
    if maturity_years <= 0.0 or implied_vol <= 0.0:
        raise ValueError("maturity_years and implied_vol must be positive for analytic Greeks")
    sqrt_t = math.sqrt(maturity_years)
    d1 = (
        math.log(spot / strike) + (rate + 0.5 * implied_vol * implied_vol) * maturity_years
    ) / (implied_vol * sqrt_t)
    d2 = d1 - implied_vol * sqrt_t
    nd1 = _market_data_normal_cdf(d1)
    pdf_d1 = _market_data_normal_pdf(d1)
    discount = math.exp(-rate * maturity_years)
    return {
        "delta": nd1,
        "gamma": pdf_d1 / (spot * implied_vol * sqrt_t),
        "vega": spot * pdf_d1 * sqrt_t,
        "rho": strike * maturity_years * discount * _market_data_normal_cdf(d2),
        "theta": -((spot * pdf_d1 * implied_vol) / (2.0 * sqrt_t)) - rate * strike * discount * _market_data_normal_cdf(d2),
    }


def _market_data_xorshift64_star(state: int) -> Tuple[int, int]:
    state &= _MONTE_CARLO_PRICING_UINT64_MASK
    state ^= state >> 12
    state &= _MONTE_CARLO_PRICING_UINT64_MASK
    state ^= (state << 25) & _MONTE_CARLO_PRICING_UINT64_MASK
    state &= _MONTE_CARLO_PRICING_UINT64_MASK
    state ^= state >> 27
    state &= _MONTE_CARLO_PRICING_UINT64_MASK
    return state, (state * 2685821657736338717) & _MONTE_CARLO_PRICING_UINT64_MASK


def _market_data_uniform_from_uint64(raw_value: int) -> float:
    return max(float(raw_value >> 11) * _MONTE_CARLO_PRICING_UINT53_SCALE, _MONTE_CARLO_PRICING_MIN_UNIFORM)


def _market_data_box_muller_z0(state: int) -> Tuple[int, float]:
    state, raw_u1 = _market_data_xorshift64_star(state)
    state, raw_u2 = _market_data_xorshift64_star(state)
    u1 = _market_data_uniform_from_uint64(raw_u1)
    u2 = _market_data_uniform_from_uint64(raw_u2)
    radius = math.sqrt(-2.0 * math.log(u1))
    angle = 2.0 * math.pi * u2
    return state, radius * math.cos(angle)


def _market_data_mean_and_std_error(sum_value: float, sum_sq_value: float, observation_count: int) -> Tuple[float, float]:
    if observation_count <= 0:
        return 0.0, 0.0
    mean = sum_value / float(observation_count)
    if observation_count == 1:
        return mean, 0.0
    variance = max(
        (sum_sq_value - (sum_value * sum_value) / float(observation_count)) / float(observation_count - 1),
        0.0,
    )
    return mean, math.sqrt(variance / float(observation_count))


def hala_finance_market_data_monte_carlo_pricing_task_ticket() -> MonteCarloPricingTaskTicket:
    curve_row = None
    vol_row = None
    for row in hala_finance_market_data_yield_curve_fitting_bridge_sample().fitted_rows:
        if row.query_id == "curve_fit_query_9m" and row.workflow_id == "pricing_and_calibration_experiments":
            curve_row = row
            break
    for row in hala_finance_market_data_volatility_surface_interpolation_sample().interpolated_rows:
        if row.query_id == "surface_query_linear_tenor_atm":
            vol_row = row
            break
    if curve_row is None or vol_row is None:
        raise ValueError("Monte Carlo pricing ticket depends on existing curve and volatility benchmark rows")

    exposure_report = hala_finance_market_data_exposure_report_sample()
    yield_curve_panel = hala_finance_market_data_yield_curve_panel_warehouse()
    return MonteCarloPricingTaskTicket(
        ticket_id="mc_pricing_cn_a_call_9m_atm_20260320",
        workflow_id="pricing_and_calibration_experiments",
        scenario_id="option_research_us_equity_surface",
        underlying_id=hala_finance_market_data_volatility_surface_nodes()[0].underlying_id,
        curve_query_id=curve_row.query_id,
        curve_workflow_id=curve_row.workflow_id,
        curve_version_id=curve_row.version_id,
        factor_report_id=exposure_report.report_id,
        volatility_surface_id=vol_row.surface_id,
        volatility_query_id=vol_row.query_id,
        option_type="call",
        exercise_style="european",
        valuation_date=exposure_report.asof_date,
        maturity_years=curve_row.tenor_years,
        spot=100.0,
        strike=100.0,
        risk_free_rate_percent=curve_row.fitted_zero_rate_percent,
        implied_vol=vol_row.interpolated_vol,
        simulation_count=8192,
        time_step_count=48,
        antithetic=True,
        rng_seed=0xD20260320,
        confidence_level=0.95,
        input_assets=(
            "public_samples/option_research_us_equity_surface",
            yield_curve_panel.asset_path,
            exposure_report.asset_path,
            "internal_samples/volatility_surface_interpolation_benchmark",
        ),
        report_asset="pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm",
        diagnostics_asset="pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/diagnostics",
        lineage_asset="pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/lineage",
        diagnostic_code="HALA_FINANCE_MARKET_DATA_MC_TASK_TICKET_READY",
    )


def hala_finance_market_data_monte_carlo_pricing_sample(
    ticket: Optional[MonteCarloPricingTaskTicket] = None,
) -> MonteCarloPricingResult:
    task_ticket = ticket or hala_finance_market_data_monte_carlo_pricing_task_ticket()
    if task_ticket.simulation_count <= 0 or (task_ticket.simulation_count % 2) != 0:
        raise ValueError("simulation_count must be a positive even number for antithetic pairing")
    if task_ticket.time_step_count <= 0:
        raise ValueError("time_step_count must be positive")
    if task_ticket.spot <= 0.0 or task_ticket.strike <= 0.0:
        raise ValueError("spot and strike must be positive")
    if task_ticket.maturity_years <= 0.0 or task_ticket.implied_vol <= 0.0:
        raise ValueError("maturity_years and implied_vol must be positive")

    rate = float(task_ticket.risk_free_rate_percent) / 100.0
    implied_vol = float(task_ticket.implied_vol)
    spot = float(task_ticket.spot)
    strike = float(task_ticket.strike)
    maturity_years = float(task_ticket.maturity_years)
    time_step_count = int(task_ticket.time_step_count)
    pair_count = int(task_ticket.simulation_count // 2)
    confidence_z = _market_data_confidence_z_score(float(task_ticket.confidence_level))
    spot_bump = max(1.0, 0.01 * spot)
    vol_bump = 0.01
    rate_bump = 0.0005
    time_bump = min(1.0 / 365.0, maturity_years / 8.0)
    if maturity_years - time_bump <= 0.0:
        time_bump = maturity_years * 0.25

    sigma_up = implied_vol + vol_bump
    sigma_down = max(implied_vol - vol_bump, 1.0e-6)
    rate_up = rate + rate_bump
    rate_down = rate - rate_bump
    maturity_up = maturity_years + time_bump
    maturity_down = max(maturity_years - time_bump, 1.0e-6)

    log_spot = math.log(spot)
    log_spot_up = math.log(spot + spot_bump)
    log_spot_down = math.log(max(spot - spot_bump, 1.0e-6))

    base_dt = maturity_years / float(time_step_count)
    base_drift = (rate - 0.5 * implied_vol * implied_vol) * base_dt
    base_diffusion = implied_vol * math.sqrt(base_dt)
    sigma_up_drift = (rate - 0.5 * sigma_up * sigma_up) * base_dt
    sigma_up_diffusion = sigma_up * math.sqrt(base_dt)
    sigma_down_drift = (rate - 0.5 * sigma_down * sigma_down) * base_dt
    sigma_down_diffusion = sigma_down * math.sqrt(base_dt)
    rate_up_drift = (rate_up - 0.5 * implied_vol * implied_vol) * base_dt
    rate_down_drift = (rate_down - 0.5 * implied_vol * implied_vol) * base_dt
    maturity_up_dt = maturity_up / float(time_step_count)
    maturity_up_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_up_dt
    maturity_up_diffusion = implied_vol * math.sqrt(maturity_up_dt)
    maturity_down_dt = maturity_down / float(time_step_count)
    maturity_down_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_down_dt
    maturity_down_diffusion = implied_vol * math.sqrt(maturity_down_dt)

    base_discount = math.exp(-rate * maturity_years)
    rate_up_discount = math.exp(-rate_up * maturity_years)
    rate_down_discount = math.exp(-rate_down * maturity_years)
    maturity_up_discount = math.exp(-rate * maturity_up)
    maturity_down_discount = math.exp(-rate * maturity_down)

    price_sum = 0.0
    price_sum_sq = 0.0
    greek_sums = {greek_id: 0.0 for greek_id in _MONTE_CARLO_PRICING_GREEK_ORDER}
    greek_sum_sqs = {greek_id: 0.0 for greek_id in _MONTE_CARLO_PRICING_GREEK_ORDER}
    rng_state = int(task_ticket.rng_seed)

    for _ in range(pair_count):
        log_base_pos = log_spot
        log_base_neg = log_spot
        log_spot_up_pos = log_spot_up
        log_spot_up_neg = log_spot_up
        log_spot_down_pos = log_spot_down
        log_spot_down_neg = log_spot_down
        log_sigma_up_pos = log_spot
        log_sigma_up_neg = log_spot
        log_sigma_down_pos = log_spot
        log_sigma_down_neg = log_spot
        log_rate_up_pos = log_spot
        log_rate_up_neg = log_spot
        log_rate_down_pos = log_spot
        log_rate_down_neg = log_spot
        log_maturity_up_pos = log_spot
        log_maturity_up_neg = log_spot
        log_maturity_down_pos = log_spot
        log_maturity_down_neg = log_spot

        for _step in range(time_step_count):
            rng_state, normal_z = _market_data_box_muller_z0(rng_state)
            log_base_pos += base_drift + base_diffusion * normal_z
            log_base_neg += base_drift - base_diffusion * normal_z
            log_spot_up_pos += base_drift + base_diffusion * normal_z
            log_spot_up_neg += base_drift - base_diffusion * normal_z
            log_spot_down_pos += base_drift + base_diffusion * normal_z
            log_spot_down_neg += base_drift - base_diffusion * normal_z
            log_sigma_up_pos += sigma_up_drift + sigma_up_diffusion * normal_z
            log_sigma_up_neg += sigma_up_drift - sigma_up_diffusion * normal_z
            log_sigma_down_pos += sigma_down_drift + sigma_down_diffusion * normal_z
            log_sigma_down_neg += sigma_down_drift - sigma_down_diffusion * normal_z
            log_rate_up_pos += rate_up_drift + base_diffusion * normal_z
            log_rate_up_neg += rate_up_drift - base_diffusion * normal_z
            log_rate_down_pos += rate_down_drift + base_diffusion * normal_z
            log_rate_down_neg += rate_down_drift - base_diffusion * normal_z
            log_maturity_up_pos += maturity_up_drift + maturity_up_diffusion * normal_z
            log_maturity_up_neg += maturity_up_drift - maturity_up_diffusion * normal_z
            log_maturity_down_pos += maturity_down_drift + maturity_down_diffusion * normal_z
            log_maturity_down_neg += maturity_down_drift - maturity_down_diffusion * normal_z

        price_observation = 0.5 * (
            base_discount * max(math.exp(log_base_pos) - strike, 0.0)
            + base_discount * max(math.exp(log_base_neg) - strike, 0.0)
        )
        spot_up_observation = 0.5 * (
            base_discount * max(math.exp(log_spot_up_pos) - strike, 0.0)
            + base_discount * max(math.exp(log_spot_up_neg) - strike, 0.0)
        )
        spot_down_observation = 0.5 * (
            base_discount * max(math.exp(log_spot_down_pos) - strike, 0.0)
            + base_discount * max(math.exp(log_spot_down_neg) - strike, 0.0)
        )
        sigma_up_observation = 0.5 * (
            base_discount * max(math.exp(log_sigma_up_pos) - strike, 0.0)
            + base_discount * max(math.exp(log_sigma_up_neg) - strike, 0.0)
        )
        sigma_down_observation = 0.5 * (
            base_discount * max(math.exp(log_sigma_down_pos) - strike, 0.0)
            + base_discount * max(math.exp(log_sigma_down_neg) - strike, 0.0)
        )
        rate_up_observation = 0.5 * (
            rate_up_discount * max(math.exp(log_rate_up_pos) - strike, 0.0)
            + rate_up_discount * max(math.exp(log_rate_up_neg) - strike, 0.0)
        )
        rate_down_observation = 0.5 * (
            rate_down_discount * max(math.exp(log_rate_down_pos) - strike, 0.0)
            + rate_down_discount * max(math.exp(log_rate_down_neg) - strike, 0.0)
        )
        maturity_up_observation = 0.5 * (
            maturity_up_discount * max(math.exp(log_maturity_up_pos) - strike, 0.0)
            + maturity_up_discount * max(math.exp(log_maturity_up_neg) - strike, 0.0)
        )
        maturity_down_observation = 0.5 * (
            maturity_down_discount * max(math.exp(log_maturity_down_pos) - strike, 0.0)
            + maturity_down_discount * max(math.exp(log_maturity_down_neg) - strike, 0.0)
        )

        price_sum += price_observation
        price_sum_sq += price_observation * price_observation

        greek_observations = {
            "delta": (spot_up_observation - spot_down_observation) / (2.0 * spot_bump),
            "gamma": (spot_up_observation - 2.0 * price_observation + spot_down_observation) / (spot_bump * spot_bump),
            "vega": (sigma_up_observation - sigma_down_observation) / (2.0 * vol_bump),
            "rho": (rate_up_observation - rate_down_observation) / (2.0 * rate_bump),
            "theta": (maturity_down_observation - maturity_up_observation) / (2.0 * time_bump),
        }
        for greek_id, observation in greek_observations.items():
            greek_sums[greek_id] += observation
            greek_sum_sqs[greek_id] += observation * observation

    price_estimate, price_std_error = _market_data_mean_and_std_error(price_sum, price_sum_sq, pair_count)
    confidence_interval_low = price_estimate - confidence_z * price_std_error
    confidence_interval_high = price_estimate + confidence_z * price_std_error
    analytic_price = _market_data_black_scholes_call_price(spot, strike, rate, implied_vol, maturity_years)
    analytic_greeks = _market_data_black_scholes_call_greeks(spot, strike, rate, implied_vol, maturity_years)
    price_abs_error = abs(price_estimate - analytic_price)
    price_relative_error = price_abs_error / max(abs(analytic_price), 1.0e-12)

    bump_sizes = {
        "delta": spot_bump,
        "gamma": spot_bump,
        "vega": vol_bump,
        "rho": rate_bump,
        "theta": time_bump,
    }
    greek_rows = []
    max_abs_greek_error = 0.0
    max_relative_greek_error = 0.0
    for greek_id in _MONTE_CARLO_PRICING_GREEK_ORDER:
        estimate, std_error = _market_data_mean_and_std_error(
            greek_sums[greek_id],
            greek_sum_sqs[greek_id],
            pair_count,
        )
        analytic_reference = analytic_greeks[greek_id]
        abs_error = abs(estimate - analytic_reference)
        relative_error = abs_error / max(abs(analytic_reference), 1.0e-12)
        max_abs_greek_error = max(max_abs_greek_error, abs_error)
        max_relative_greek_error = max(max_relative_greek_error, relative_error)
        greek_rows.append(
            GreeksResultRow(
                greek_id=greek_id,
                estimate=estimate,
                analytic_reference=analytic_reference,
                std_error=std_error,
                abs_error=abs_error,
                relative_error=relative_error,
                bump_size=bump_sizes[greek_id],
                diagnostic_code=(
                    "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_READY"
                    if relative_error <= 0.12
                    else "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_NOISY"
                ),
            )
        )

    analytic_price_in_confidence_interval = confidence_interval_low <= analytic_price <= confidence_interval_high
    warehouse = GreeksResultWarehouse(
        warehouse_id="greeks_result_warehouse_cn_a_call_9m_atm_20260320",
        ticket_id=task_ticket.ticket_id,
        workflow_id=task_ticket.workflow_id,
        row_count=len(greek_rows),
        report_asset="pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/report",
        diagnostics_asset="pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/diagnostics",
        lineage_asset="pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/lineage",
        archive_asset="pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/archive",
        diagnostic_code="HALA_FINANCE_MARKET_DATA_GREEKS_WAREHOUSE_READY",
    )
    summary = MonteCarloPricingSummary(
        lane_id="cuda_monte_carlo_parallel_lane",
        acceptance_case_id=task_ticket.scenario_id,
        sample_asset="internal_samples/monte_carlo_pricing_european_call",
        simulation_count=task_ticket.simulation_count,
        antithetic_pair_count=pair_count,
        time_step_count=task_ticket.time_step_count,
        rng_seed=task_ticket.rng_seed,
        confidence_level=task_ticket.confidence_level,
        analytic_price=analytic_price,
        price_estimate=price_estimate,
        price_std_error=price_std_error,
        confidence_interval_low=confidence_interval_low,
        confidence_interval_high=confidence_interval_high,
        price_abs_error=price_abs_error,
        price_relative_error=price_relative_error,
        max_abs_greek_error=max_abs_greek_error,
        max_relative_greek_error=max_relative_greek_error,
        analytic_price_in_confidence_interval=analytic_price_in_confidence_interval,
        diagnostic_code=(
            "HALA_FINANCE_MARKET_DATA_MC_PRICING_READY"
            if analytic_price_in_confidence_interval and price_relative_error <= 0.03 and max_relative_greek_error <= 0.12
            else "HALA_FINANCE_MARKET_DATA_MC_PRICING_REVIEW_REQUIRED"
        ),
    )
    return MonteCarloPricingResult(
        task_ticket=task_ticket,
        greek_rows=tuple(greek_rows),
        warehouse=warehouse,
        summary=summary,
    )


def hala_finance_market_data_greeks_result_rows() -> Tuple[GreeksResultRow, ...]:
    return hala_finance_market_data_monte_carlo_pricing_sample().greek_rows


def hala_finance_market_data_greeks_result_warehouse() -> GreeksResultWarehouse:
    return hala_finance_market_data_monte_carlo_pricing_sample().warehouse


def hala_finance_market_data_monte_carlo_pricing_benchmark_snapshot() -> Dict[str, Any]:
    result = hala_finance_market_data_monte_carlo_pricing_sample()
    return {
        "asset_id": "monte_carlo_pricing_benchmark",
        "asset_path": result.summary.sample_asset,
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "task_ticket": result.task_ticket.to_dict(),
        "greek_rows": [row.to_dict() for row in result.greek_rows],
        "warehouse": result.warehouse.to_dict(),
        "summary": result.summary.to_dict(),
    }


def hala_finance_market_data_monte_carlo_pricing_benchmark_json() -> str:
    return json.dumps(
        hala_finance_market_data_monte_carlo_pricing_benchmark_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_greeks_result_warehouse_snapshot() -> Dict[str, Any]:
    result = hala_finance_market_data_monte_carlo_pricing_sample()
    warehouse = result.warehouse
    return {
        "asset_id": "greeks_result_warehouse",
        "asset_path": warehouse.report_asset.rsplit("/", maxsplit=1)[0],
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "warehouse": warehouse.to_dict(),
        "task_ticket": result.task_ticket.to_dict(),
        "greek_rows": [row.to_dict() for row in result.greek_rows],
        "max_abs_greek_error": result.summary.max_abs_greek_error,
        "max_relative_greek_error": result.summary.max_relative_greek_error,
    }


def hala_finance_market_data_greeks_result_warehouse_json() -> str:
    return json.dumps(
        hala_finance_market_data_greeks_result_warehouse_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def _market_data_public_sample_contract(
    case_id: str,
    deliverable_id: str,
) -> Tuple[
    MarketDataAcceptanceCase,
    MarketDataStageDeliverable,
    Tuple[MarketDataAcceptanceGate, ...],
    Optional[MarketDataTemplateAsset],
]:
    acceptance_case = hala_finance_market_data_acceptance_case_find(case_id)
    if acceptance_case is None:
        raise ValueError(f"unknown public sample acceptance case: {case_id}")
    deliverable = hala_finance_market_data_stage_deliverable_find(deliverable_id)
    if deliverable is None:
        raise ValueError(f"unknown public sample stage deliverable: {deliverable_id}")
    gates = []
    for gate_id in acceptance_case.metric_focus:
        gate = hala_finance_market_data_acceptance_gate_find(gate_id)
        if gate is None:
            normalized = _normalize_market_data_token(gate_id)
            for candidate in hala_finance_market_data_acceptance_gates():
                if _normalize_market_data_token(candidate.dimension.value) == normalized:
                    gate = candidate
                    break
        if gate is None:
            raise ValueError(f"missing acceptance gate for public sample: {gate_id}")
        gates.append(gate)
    return (
        acceptance_case,
        deliverable,
        tuple(gates),
        hala_finance_market_data_template_asset_find(case_id),
    )


def _market_data_option_research_public_sample_snapshot() -> Dict[str, Any]:
    acceptance_case, deliverable, gates, template_asset = _market_data_public_sample_contract(
        "option_research_us_equity_surface",
        "freeze_option_public_sample",
    )
    workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
        "pricing_and_calibration_experiments",
        _MARKET_DATA_PRICING_PUBLIC_SAMPLE_ROLE_ID,
        _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
    )
    order_book_entry = hala_finance_market_data_catalog_entry_find("options_l2_order_book_sse50etf")
    if order_book_entry is None:
        raise ValueError("option research public sample requires the frozen order-book catalog entry")
    monte_carlo_result = hala_finance_market_data_monte_carlo_pricing_sample()
    payload: Dict[str, Any] = {
        "asset_id": acceptance_case.case_id,
        "display_name": "Option Research US Equity Surface",
        "asset_path": _MARKET_DATA_OPTION_PUBLIC_SAMPLE_ASSET,
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "stage_deliverable": deliverable.to_dict(),
        "acceptance_case": acceptance_case.to_dict(),
        "acceptance_gates": [gate.to_dict() for gate in gates],
        "workflow_session_asset_bundle": workflow_bundle.to_dict(),
        "market_data_entry": order_book_entry.to_dict(),
        "volatility_surface_nodes": [
            node.to_dict() for node in hala_finance_market_data_volatility_surface_nodes()
        ],
        "volatility_surface_queries": [
            query.to_dict() for query in hala_finance_market_data_volatility_surface_query_sample()
        ],
        "volatility_surface_reference_rows": [
            row.to_dict()
            for row in hala_finance_market_data_volatility_surface_interpolated_reference_sample()
        ],
        "pricing_task_ticket": monte_carlo_result.task_ticket.to_dict(),
        "greeks_result_warehouse": monte_carlo_result.warehouse.to_dict(),
        "greek_rows": [row.to_dict() for row in monte_carlo_result.greek_rows],
        "pricing_summary": monte_carlo_result.summary.to_dict(),
        "diagnostics": [
            _info(
                "HALA_FINANCE_MARKET_DATA_OPTION_PUBLIC_SAMPLE_READY",
                "option research public sample is frozen with pricing, surface, and workflow-session evidence",
                anchor_date=_MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
                effective_session_date=workflow_bundle.effective_session_date,
                greek_row_count=len(monte_carlo_result.greek_rows),
            ).to_dict()
        ],
    }
    if template_asset is not None:
        payload["template_asset"] = template_asset.to_dict()
    return payload


def _market_data_option_research_public_sample_json() -> str:
    return json.dumps(
        _market_data_option_research_public_sample_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def _market_data_fixed_income_public_sample_snapshot() -> Dict[str, Any]:
    acceptance_case, deliverable, gates, template_asset = _market_data_public_sample_contract(
        "fixed_income_cny_curve_pack",
        "freeze_rates_public_sample",
    )
    workflow_bundle = hala_finance_market_data_workflow_session_asset_bundle(
        "pricing_and_calibration_experiments",
        _MARKET_DATA_PRICING_PUBLIC_SAMPLE_ROLE_ID,
        _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
    )
    curve_entry = hala_finance_market_data_catalog_entry_find("cny_irs_yield_curve_panel")
    if curve_entry is None:
        raise ValueError("fixed income public sample requires the frozen yield-curve catalog entry")
    yield_curve_panel = hala_finance_market_data_yield_curve_panel_warehouse()
    diagnostics_summary = hala_finance_market_data_yield_curve_panel_diagnostics_summary()
    latest_version = hala_finance_market_data_yield_curve_panel_version_on_or_before(
        workflow_bundle.effective_session_date or _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE
    )
    quote_rows = hala_finance_market_data_yield_curve_fitting_quotes()
    query_rows = hala_finance_market_data_yield_curve_fitting_query_sample()
    reference_rows = hala_finance_market_data_yield_curve_fitted_reference_sample()
    factor_summary = hala_finance_market_data_factor_exposure_report_summary()
    payload: Dict[str, Any] = {
        "asset_id": acceptance_case.case_id,
        "display_name": "Fixed Income CNY Curve Pack",
        "asset_path": _MARKET_DATA_FIXED_INCOME_PUBLIC_SAMPLE_ASSET,
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "stage_deliverable": deliverable.to_dict(),
        "acceptance_case": acceptance_case.to_dict(),
        "acceptance_gates": [gate.to_dict() for gate in gates],
        "workflow_session_asset_bundle": workflow_bundle.to_dict(),
        "market_data_entry": curve_entry.to_dict(),
        "yield_curve_panel_warehouse": yield_curve_panel.to_dict(),
        "yield_curve_panel_diagnostics_summary": diagnostics_summary.to_dict(),
        "latest_panel_version": latest_version.to_dict() if latest_version is not None else None,
        "yield_curve_quotes": [quote.to_dict() for quote in quote_rows],
        "yield_curve_queries": [query.to_dict() for query in query_rows],
        "yield_curve_reference_rows": [row.to_dict() for row in reference_rows],
        "factor_exposure_report_summary": factor_summary.to_dict(),
        "diagnostics": [
            _info(
                "HALA_FINANCE_MARKET_DATA_FIXED_INCOME_PUBLIC_SAMPLE_READY",
                "fixed income curve pack is frozen with panel traceability and curve-fitting reference rows",
                anchor_date=_MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
                effective_session_date=workflow_bundle.effective_session_date,
                quote_count=len(quote_rows),
                query_count=len(query_rows),
            ).to_dict()
        ],
    }
    if template_asset is not None:
        payload["template_asset"] = template_asset.to_dict()
    return payload


def _market_data_fixed_income_public_sample_json() -> str:
    return json.dumps(
        _market_data_fixed_income_public_sample_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def _market_data_permissioned_pipeline_public_sample_snapshot() -> Dict[str, Any]:
    acceptance_case, deliverable, gates, _template_asset = _market_data_public_sample_contract(
        "permissioned_tick_to_feature_pipeline",
        "freeze_permissioned_pipeline_sample",
    )
    workflow_bundle, _, _, factor_bundle = _market_data_sequence_lane_factor_assets(
        _MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE
    )
    tick_entry = hala_finance_market_data_catalog_entry_find("futures_tick_trades_cffex_if")
    factor_entry = hala_finance_market_data_catalog_entry_find("cn_equity_style_factor_pack")
    if tick_entry is None or factor_entry is None:
        raise ValueError("permissioned pipeline public sample requires the frozen tick and factor entries")
    raw_rows = hala_finance_market_data_permissioned_tick_feature_sample()
    repaired = hala_finance_market_data_missing_value_repair_sample()
    clipping_input = hala_finance_market_data_outlier_clipping_input_sample()
    clipped = hala_finance_market_data_outlier_clipping_sample()
    return {
        "asset_id": acceptance_case.case_id,
        "display_name": "Permissioned Tick To Feature Pipeline",
        "asset_path": _MARKET_DATA_PERMISSIONED_PIPELINE_PUBLIC_SAMPLE_ASSET,
        "schema_version": HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        "version_tag": HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        "stage_deliverable": deliverable.to_dict(),
        "acceptance_case": acceptance_case.to_dict(),
        "acceptance_gates": [gate.to_dict() for gate in gates],
        "workflow_session_asset_bundle": workflow_bundle.to_dict(),
        "required_market_data_entries": [
            tick_entry.to_dict(),
            factor_entry.to_dict(),
        ],
        "input_rows": [row.to_dict() for row in raw_rows],
        "missing_value_repair": repaired.to_dict(),
        "outlier_clipping_input_rows": [row.to_dict() for row in clipping_input],
        "outlier_clipping": clipped.to_dict(),
        "factor_library_exposure_bundle": factor_bundle.to_dict(),
        "diagnostics": [
            _info(
                "HALA_FINANCE_MARKET_DATA_PERMISSIONED_PIPELINE_PUBLIC_SAMPLE_READY",
                "permissioned tick-to-feature public sample is frozen with access, repair, clipping, and factor outputs",
                anchor_date=_MARKET_DATA_PUBLIC_SAMPLE_ANCHOR_DATE,
                effective_session_date=workflow_bundle.effective_session_date,
                repaired_count=repaired.summary.repaired_count,
                clipped_count=clipped.summary.clipped_count,
            ).to_dict()
        ],
    }


def _market_data_permissioned_pipeline_public_sample_json() -> str:
    return json.dumps(
        _market_data_permissioned_pipeline_public_sample_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_formal_objects() -> Tuple[MarketDataFormalObject, ...]:
    return (
        MarketDataFormalObject(
            "market_data_catalog",
            "Market Data Catalog",
            "market_data_directory/catalog_asset",
            "catalog_asset",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "market_data_access_and_permission_management",
            "desktop_shell.workspace",
        ),
        MarketDataFormalObject(
            "trading_calendar_service",
            "Trading Calendar Service",
            "market_data_directory/trading_calendar_service",
            "calendar_service",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "market_data_access_and_permission_management",
            "task_scheduler",
        ),
        MarketDataFormalObject(
            "dataset_access_grant",
            "Dataset Access Grant Registry",
            "market_data_directory/dataset_access_grant_registry",
            "permission_governance",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "market_data_access_and_permission_management",
            "project_space",
        ),
        MarketDataFormalObject(
            "market_data_access_strategy",
            "Market Data Access Strategy Registry",
            _MARKET_DATA_ACCESS_STRATEGY_REGISTRY_ASSET,
            "access_strategy_registry",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "market_data_access_and_permission_management",
            "desktop_shell.workspace",
        ),
        MarketDataFormalObject(
            "yield_curve_panel_warehouse",
            "Yield Curve Panel Warehouse",
            "fixed_income/yield_curve_panel_warehouse",
            "warehouse_asset",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "pricing_and_calibration_experiments",
            "project_space",
        ),
        MarketDataFormalObject(
            "factor_library",
            "Factor Library",
            "factor_research/factor_library",
            "library_asset",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "sequence_cleaning_and_feature_construction",
            "desktop_shell.workspace",
        ),
        MarketDataFormalObject(
            "factor_exposure_report",
            "Factor Exposure Report",
            "factor_research/exposure_reports/latest",
            "report_asset",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "pricing_and_calibration_experiments",
            "project_space",
        ),
    )


def hala_finance_market_data_workflow_contracts() -> Tuple[MarketDataWorkflowContract, ...]:
    return (
        MarketDataWorkflowContract(
            "market_data_access_and_permission_management",
            "Market Data Access And Permission Management",
            ("market_data_catalog", "trading_calendar_service", "dataset_access_grant"),
            ("market_data_catalog", "dataset_access_grant", "market_data_access_strategy"),
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
        ),
        MarketDataWorkflowContract(
            "sequence_cleaning_and_feature_construction",
            "Sequence Cleaning And Feature Construction",
            ("market_data_catalog", "trading_calendar_service", "factor_library"),
            ("factor_library", "factor_exposure_report"),
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
        ),
        MarketDataWorkflowContract(
            "pricing_and_calibration_experiments",
            "Pricing And Calibration Experiments",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse", "factor_exposure_report"),
            ("yield_curve_panel_warehouse", "factor_exposure_report"),
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )


def hala_finance_market_data_acceptance_gates() -> Tuple[MarketDataAcceptanceGate, ...]:
    return (
        MarketDataAcceptanceGate(
            "formal_object_coverage",
            MarketDataGateDimension.FUNCTIONAL_COVERAGE,
            "required_formal_object_coverage_ratio",
            ">=",
            1.0,
            "ratio",
            "market_data_directory/catalog_asset",
        ),
        MarketDataAcceptanceGate(
            "public_workflow_service_coverage",
            MarketDataGateDimension.FUNCTIONAL_COVERAGE,
            "public_workflow_service_coverage_ratio",
            ">=",
            1.0,
            "ratio",
            "market_data_directory/trading_calendar_service",
        ),
        MarketDataAcceptanceGate(
            "pricing_correctness_and_numerical_stability",
            MarketDataGateDimension.PRICING_CORRECTNESS_AND_NUMERICAL_STABILITY,
            "max_relative_curve_or_surface_error",
            "<=",
            1.0e-8,
            "relative_error",
            "public_samples/option_research_us_equity_surface",
        ),
        MarketDataAcceptanceGate(
            "risk_consistency",
            MarketDataGateDimension.RISK_CONSISTENCY,
            "cross_workflow_risk_delta_gap",
            "<=",
            0.5,
            "bp",
            "public_samples/fixed_income_cny_curve_pack",
        ),
        MarketDataAcceptanceGate(
            "throughput_and_memory_efficiency",
            MarketDataGateDimension.THROUGHPUT_AND_MEMORY_EFFICIENCY,
            "min_tick_to_feature_rows_per_second",
            ">=",
            250000.0,
            "rows_per_second",
            "performance_profiles/throughput_memory_baseline",
        ),
        MarketDataAcceptanceGate(
            "memory_budget_per_row",
            MarketDataGateDimension.THROUGHPUT_AND_MEMORY_EFFICIENCY,
            "max_intermediate_bytes_per_row",
            "<=",
            256.0,
            "bytes_per_row",
            "performance_profiles/throughput_memory_baseline",
        ),
    )


def hala_finance_market_data_acceptance_cases() -> Tuple[MarketDataAcceptanceCase, ...]:
    return (
        MarketDataAcceptanceCase(
            "option_research_us_equity_surface",
            "Option and derivatives research sample with surface and order book assets",
            "pricing_and_calibration_experiments",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse"),
            ("pricing_correctness_and_numerical_stability", "throughput_and_memory_efficiency"),
            "public_samples/option_research_us_equity_surface",
            True,
        ),
        MarketDataAcceptanceCase(
            "fixed_income_cny_curve_pack",
            "Fixed income and yield curve analysis sample for CNY IRS",
            "pricing_and_calibration_experiments",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse", "factor_exposure_report"),
            ("pricing_correctness_and_numerical_stability", "risk_consistency"),
            "public_samples/fixed_income_cny_curve_pack",
            True,
        ),
        MarketDataAcceptanceCase(
            "permissioned_tick_to_feature_pipeline",
            "Permission-controlled tick to feature workflow with factor output",
            "sequence_cleaning_and_feature_construction",
            ("market_data_catalog", "trading_calendar_service", "dataset_access_grant", "factor_library"),
            ("throughput_and_memory_efficiency", "functional_coverage"),
            "public_samples/permissioned_tick_to_feature_pipeline",
            True,
        ),
        MarketDataAcceptanceCase(
            "corporate_action_adjustment_benchmark",
            "Internal benchmark for corporate action adjustment traceability",
            "sequence_cleaning_and_feature_construction",
            ("market_data_catalog", "trading_calendar_service"),
            ("pricing_correctness_and_numerical_stability", "risk_consistency"),
            "internal_samples/corporate_action_adjustment_benchmark",
            False,
        ),
        MarketDataAcceptanceCase(
            "volatility_surface_interpolation_benchmark",
            "Internal benchmark for unified volatility surface interpolation diagnostics",
            "pricing_and_calibration_experiments",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse"),
            ("pricing_correctness_and_numerical_stability", "throughput_and_memory_efficiency"),
            "internal_samples/volatility_surface_interpolation_benchmark",
            False,
        ),
        MarketDataAcceptanceCase(
            "yield_curve_fitting_bridge_validation",
            "Internal validation for workflow-coupled yield curve fitting",
            "pricing_and_calibration_experiments",
            ("market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse", "factor_exposure_report"),
            ("pricing_correctness_and_numerical_stability", "risk_consistency"),
            "internal_samples/yield_curve_fitting_bridge_validation",
            False,
        ),
    )


def hala_finance_market_data_acceptance_suite() -> MarketDataAcceptanceSuite:
    # The public suite keeps throughput and memory as one summarized gate.
    summary_gates = tuple(
        gate for gate in hala_finance_market_data_acceptance_gates() if gate.gate_id != "memory_budget_per_row"
    )
    return MarketDataAcceptanceSuite(
        suite_id="hala_finance_market_data_acceptance_suite",
        cases=hala_finance_market_data_acceptance_cases(),
        gates=summary_gates,
    )


def hala_finance_market_data_template_assets() -> Tuple[MarketDataTemplateAsset, ...]:
    return (
        MarketDataTemplateAsset(
            "market_data_directory_contract",
            "Formal market data catalog contract and comparison view",
            "market_data_access_and_permission_management",
            "documentation/market_data_directory_contract",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "statsmodels_object_hint_reference",
        ),
        MarketDataTemplateAsset(
            "trading_calendar_roll_workflow",
            "Trading calendar driven scheduling template",
            "market_data_access_and_permission_management",
            "templates/trading_calendar_roll_workflow",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "zipline_capability_threshold",
        ),
        MarketDataTemplateAsset(
            "option_research_us_equity_surface",
            "Public sample for option and derivatives research",
            "pricing_and_calibration_experiments",
            "public_samples/option_research_us_equity_surface",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "quantlib_workflow_reference",
        ),
        MarketDataTemplateAsset(
            "fixed_income_cny_curve_pack",
            "Public sample for fixed income and yield curve analysis",
            "pricing_and_calibration_experiments",
            "public_samples/fixed_income_cny_curve_pack",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "quantlib_workflow_reference",
        ),
        MarketDataTemplateAsset(
            "yield_curve_panel_diagnostic_archive",
            "Yield curve panel metadata and lineage archive",
            "pricing_and_calibration_experiments",
            "templates/yield_curve_panel_diagnostic_archive",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "statsmodels_object_hint_reference",
        ),
        MarketDataTemplateAsset(
            "factor_library_exposure_bundle",
            "Factor library with exposure report template bundle",
            "sequence_cleaning_and_feature_construction",
            "templates/factor_library_exposure_bundle",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            "zipline_capability_threshold",
        ),
        MarketDataTemplateAsset(
            "hardware_promotion_evaluation",
            "Hardware promotion and stable degradation template",
            "pricing_and_calibration_experiments",
            "performance_profiles/hardware_promotion_evaluation",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            "quantlib_workflow_reference",
        ),
        MarketDataTemplateAsset(
            "external_bridge_exit",
            "External bridge replacement and exit plan",
            "market_data_access_and_permission_management",
            "bridge_plans/external_reference_exit",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            "quantlib_workflow_reference",
        ),
    )


def hala_finance_market_data_bridge_plans() -> Tuple[MarketDataBridgePlan, ...]:
    return (
        MarketDataBridgePlan(
            "quantlib_reference",
            "QuantLib",
            "workflow organization and acceptance threshold comparison",
            "self_owned_curve_surface_pipeline",
            "all public pricing and calibration samples pass on self-owned implementations",
            "first_usable_capability",
        ),
        MarketDataBridgePlan(
            "statsmodels_reference",
            "statsmodels",
            "object model hints and template asset wording only",
            "self_owned_object_and_template_surface",
            "formal object names and report templates are consumed without external runtime dependency",
            "foundation_frozen",
        ),
        MarketDataBridgePlan(
            "zipline_reference",
            "Zipline",
            "capability threshold and format compatibility samples",
            "self_owned_market_data_workflow_baseline",
            "CSV/TSV, vendor snapshot, calendar, and factor workflows run through self-owned assets",
            "cross_module_coordination",
        ),
    )


def hala_finance_market_data_bridge_plan_find(bridge_id: str) -> Optional[MarketDataBridgePlan]:
    for bridge in hala_finance_market_data_bridge_plans():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


def hala_finance_market_data_stage_deliverables() -> Tuple[MarketDataStageDeliverable, ...]:
    return (
        MarketDataStageDeliverable(
            "freeze_function_contracts",
            "functional_contract",
            "market_data_directory/catalog_asset",
            "market_data_access_and_permission_management",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_FUNCTION_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_performance_profile",
            "performance_profile",
            "performance_profiles/throughput_memory_baseline",
            "sequence_cleaning_and_feature_construction",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_PERFORMANCE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_diagnostics_archive",
            "diagnostic_archive",
            "templates/yield_curve_panel_diagnostic_archive",
            "pricing_and_calibration_experiments",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DIAGNOSTICS_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_documentation_contract",
            "documentation_asset",
            "documentation/market_data_directory_contract",
            "market_data_access_and_permission_management",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DOCUMENTATION_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_readiness_report",
            "stage_readiness",
            _MARKET_DATA_FOUNDATION_READINESS_ASSET,
            "market_data_access_and_permission_management",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_READINESS_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_calendar_template",
            "workflow_template",
            "templates/trading_calendar_roll_workflow",
            "market_data_access_and_permission_management",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_factor_bundle_template",
            "workflow_template",
            "templates/factor_library_exposure_bundle",
            "sequence_cleaning_and_feature_construction",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_option_public_sample",
            "public_sample",
            "public_samples/option_research_us_equity_surface",
            "pricing_and_calibration_experiments",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            True,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_rates_public_sample",
            "public_sample",
            "public_samples/fixed_income_cny_curve_pack",
            "pricing_and_calibration_experiments",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            True,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_permissioned_pipeline_sample",
            "public_sample",
            "public_samples/permissioned_tick_to_feature_pipeline",
            "sequence_cleaning_and_feature_construction",
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            True,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
        ),
        MarketDataStageDeliverable(
            "freeze_bridge_exit_plan",
            "bridge_exit_plan",
            "bridge_plans/external_reference_exit",
            "market_data_access_and_permission_management",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            False,
            "HALA_FINANCE_MARKET_DATA_DELIVERABLE_BRIDGE_READY",
        ),
    )


def hala_finance_market_data_stage_deliverable_find(
    deliverable_id: str,
) -> Optional[MarketDataStageDeliverable]:
    for deliverable in hala_finance_market_data_stage_deliverables():
        if deliverable.deliverable_id == deliverable_id:
            return deliverable
    return None


def hala_finance_market_data_promotion_rules() -> Tuple[MarketDataPromotionRule, ...]:
    return (
        MarketDataPromotionRule(
            "missing_value_repair_evaluation_lane",
            "Missing Value Repair",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FIRST_USABLE,
            "permissioned_tick_to_feature_pipeline",
            "throughput_and_memory_efficiency",
            "promote after the self-developed repair path passes the permissioned tick-to-feature workflow without bridge-only shortcuts",
            "internal_samples/missing_value_repair_evaluation/diagnostics",
        ),
        MarketDataPromotionRule(
            "outlier_clipping_evaluation_lane",
            "Outlier Clipping",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.FIRST_USABLE,
            "permissioned_tick_to_feature_pipeline",
            "throughput_and_memory_efficiency",
            "promote after the self-developed clipping path remains within the rows-per-second and bytes-per-row gates",
            "internal_samples/outlier_clipping_evaluation/diagnostics",
        ),
        MarketDataPromotionRule(
            "corporate_action_adjustment_benchmark_lane",
            "Corporate Action Adjustment",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.CROSS_MODULE,
            "corporate_action_adjustment_benchmark",
            "risk_consistency",
            "promote after the adjustment chain is benchmarkable, diagnosable, and consistent across market-data, feature, and pricing workflows",
            "internal_samples/corporate_action_adjustment_benchmark/diagnostics",
        ),
        MarketDataPromotionRule(
            "volatility_surface_interpolation_benchmark_lane",
            "Volatility Surface Interpolation",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.PERFORMANCE_CLOSURE,
            "volatility_surface_interpolation_benchmark",
            "pricing_correctness_and_numerical_stability",
            "promote after the self-developed surface interpolation path passes the shared benchmark and unified diagnostic language without topic-private failure modes",
            "internal_samples/volatility_surface_interpolation_benchmark/diagnostics",
        ),
        MarketDataPromotionRule(
            "yield_curve_fitting_bridge_evaluation",
            "Yield Curve Fitting",
            MarketDataCommitmentLevel.INTERNAL_VALIDATION,
            MarketDataCommitmentLevel.PUBLIC_MAINLINE,
            MarketDataStage.CROSS_MODULE,
            "yield_curve_fitting_bridge_validation",
            "risk_consistency",
            "promote after the self-developed curve fitting path is shared by market-data access, feature construction, and pricing workflows",
            "internal_samples/yield_curve_fitting_bridge_validation/diagnostics",
        ),
    )


def hala_finance_market_data_promotion_rule_find(lane_id: str) -> Optional[MarketDataPromotionRule]:
    for rule in hala_finance_market_data_promotion_rules():
        if rule.lane_id == lane_id:
            return rule
    return None


def hala_finance_market_data_promotion_statuses() -> Tuple[MarketDataPromotionStatus, ...]:
    missing_value_repair_ready = (
        hala_finance_market_data_missing_value_repair_sample().summary.diagnostic_code
        == "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY"
    )
    outlier_clipping_ready = (
        hala_finance_market_data_outlier_clipping_sample().summary.diagnostic_code
        == "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY"
    )
    corporate_action_ready = (
        hala_finance_market_data_corporate_action_adjusted_sample().summary.diagnostic_code
        == "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY"
    )
    volatility_surface_ready = (
        hala_finance_market_data_volatility_surface_interpolation_sample().summary.diagnostic_code
        == "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
    )
    yield_curve_ready = (
        hala_finance_market_data_yield_curve_fitting_bridge_sample().summary.diagnostic_code
        == "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY"
    )

    return (
        MarketDataPromotionStatus(
            "missing_value_repair_evaluation_lane",
            MarketDataStage.FOUNDATION_FROZEN,
            MarketDataStage.FIRST_USABLE,
            missing_value_repair_ready,
            "permissioned_tick_to_feature_pipeline",
            "throughput_and_memory_efficiency",
            (
                "promotion rule satisfied; advance missing-value repair into the first usable capability stage"
                if missing_value_repair_ready
                else "complete the self-developed missing-value repair path and pass the permissioned tick-to-feature public sample"
            ),
            (
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
                if missing_value_repair_ready
                else "HALA_FINANCE_MARKET_DATA_PROMOTION_PENDING"
            ),
        ),
        MarketDataPromotionStatus(
            "outlier_clipping_evaluation_lane",
            MarketDataStage.FOUNDATION_FROZEN,
            MarketDataStage.FIRST_USABLE,
            outlier_clipping_ready,
            "permissioned_tick_to_feature_pipeline",
            "throughput_and_memory_efficiency",
            (
                "promotion rule satisfied; advance outlier clipping into the first usable capability stage"
                if outlier_clipping_ready
                else "complete the self-developed outlier clipping path and stay within rows-per-second and bytes-per-row gates"
            ),
            (
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
                if outlier_clipping_ready
                else "HALA_FINANCE_MARKET_DATA_PROMOTION_PENDING"
            ),
        ),
        MarketDataPromotionStatus(
            "corporate_action_adjustment_benchmark_lane",
            MarketDataStage.FOUNDATION_FROZEN,
            MarketDataStage.CROSS_MODULE,
            corporate_action_ready,
            "corporate_action_adjustment_benchmark",
            "risk_consistency",
            (
                "promotion rule satisfied; advance corporate action adjustment into cross-module coordination"
                if corporate_action_ready
                else "complete a diagnosable and benchmarkable adjustment chain shared by market-data, feature, and pricing workflows"
            ),
            (
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
                if corporate_action_ready
                else "HALA_FINANCE_MARKET_DATA_PROMOTION_PENDING"
            ),
        ),
        MarketDataPromotionStatus(
            "volatility_surface_interpolation_benchmark_lane",
            MarketDataStage.FOUNDATION_FROZEN,
            MarketDataStage.PERFORMANCE_CLOSURE,
            volatility_surface_ready,
            "volatility_surface_interpolation_benchmark",
            "pricing_correctness_and_numerical_stability",
            (
                "promotion rule satisfied; advance volatility surface interpolation into performance closure"
                if volatility_surface_ready
                else "complete the self-developed surface interpolation path and bind its failures to the unified diagnostic language and benchmark suite"
            ),
            (
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
                if volatility_surface_ready
                else "HALA_FINANCE_MARKET_DATA_PROMOTION_PENDING"
            ),
        ),
        MarketDataPromotionStatus(
            "yield_curve_fitting_bridge_evaluation",
            MarketDataStage.FOUNDATION_FROZEN,
            MarketDataStage.CROSS_MODULE,
            yield_curve_ready,
            "yield_curve_fitting_bridge_validation",
            "risk_consistency",
            (
                "promotion rule satisfied; advance yield curve fitting into cross-module coordination"
                if yield_curve_ready
                else "complete the self-developed curve fitting path and keep it coupled to market-data access, feature construction, and pricing workflows"
            ),
            (
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
                if yield_curve_ready
                else "HALA_FINANCE_MARKET_DATA_PROMOTION_PENDING"
            ),
        ),
    )


def hala_finance_market_data_promotion_status_find(lane_id: str) -> Optional[MarketDataPromotionStatus]:
    for status in hala_finance_market_data_promotion_statuses():
        if status.lane_id == lane_id:
            return status
    return None


def hala_finance_market_data_freeze_readiness_report() -> MarketDataFreezeReadinessReport:
    formal_objects = hala_finance_market_data_formal_objects()
    workflows = hala_finance_market_data_workflow_contracts()
    stage_deliverables = hala_finance_market_data_stage_deliverables()
    acceptance_cases = hala_finance_market_data_acceptance_cases()
    format_contracts = hala_finance_market_data_format_contracts()
    performance_profiles = hala_finance_market_data_performance_profiles()
    reclaim_points = hala_finance_market_data_reclaim_points()
    return_paths = hala_finance_market_data_formal_asset_return_paths()
    promotion_statuses = hala_finance_market_data_promotion_statuses()
    calendar_service_coverage = hala_finance_market_data_trading_calendar_service_coverage()
    public_sample_assets = tuple(
        deliverable.asset_path for deliverable in stage_deliverables if deliverable.public_sample
    )
    ready_lane_count = sum(1 for status in promotion_statuses if status.ready_in_current_stage)
    blocking_items = tuple(status.lane_id for status in promotion_statuses if not status.ready_in_current_stage)
    public_capability_coverage_ratio = _market_data_coverage_ratio(
        hala_finance_market_data_public_capabilities(),
        _MARKET_DATA_PUBLIC_CAPABILITIES,
    )
    formal_object_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.object_id for item in formal_objects),
        _MARKET_DATA_FOUNDATION_EXPECTED_FORMAL_OBJECTS,
    )
    workflow_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.workflow_id for item in workflows),
        _MARKET_DATA_FOUNDATION_EXPECTED_WORKFLOWS,
    )
    stage_deliverable_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.deliverable_id for item in stage_deliverables),
        _MARKET_DATA_FOUNDATION_EXPECTED_STAGE_DELIVERABLES,
    )
    acceptance_case_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.case_id for item in acceptance_cases),
        _MARKET_DATA_FOUNDATION_EXPECTED_ACCEPTANCE_CASES,
    )
    public_sample_coverage_ratio = _market_data_coverage_ratio(
        public_sample_assets,
        _MARKET_DATA_FOUNDATION_EXPECTED_PUBLIC_SAMPLE_ASSETS,
    )
    format_contract_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.format_id for item in format_contracts),
        _MARKET_DATA_FOUNDATION_EXPECTED_FORMAT_CONTRACTS,
    )
    performance_profile_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.profile_id for item in performance_profiles),
        _MARKET_DATA_FOUNDATION_EXPECTED_PERFORMANCE_PROFILES,
    )
    integration_target_coverage_ratio = _market_data_coverage_ratio(
        hala_finance_market_data_integration_targets(),
        _MARKET_DATA_INTEGRATION_TARGETS,
    )
    formal_asset_return_path_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.asset_id for item in return_paths),
        _MARKET_DATA_FOUNDATION_EXPECTED_RETURN_PATHS,
    )
    shared_reclaim_point_coverage_ratio = _market_data_coverage_ratio(
        tuple(item.reclaim_id for item in reclaim_points),
        _MARKET_DATA_FOUNDATION_EXPECTED_RECLAIM_POINTS,
    )
    gate_statuses = {
        "public_capability_coverage": public_capability_coverage_ratio >= 1.0,
        "formal_object_coverage": formal_object_coverage_ratio >= 1.0,
        "workflow_coverage": workflow_coverage_ratio >= 1.0,
        "stage_deliverable_coverage": stage_deliverable_coverage_ratio >= 1.0,
        "acceptance_case_coverage": acceptance_case_coverage_ratio >= 1.0,
        "public_sample_coverage": public_sample_coverage_ratio >= 1.0,
        "format_contract_coverage": format_contract_coverage_ratio >= 1.0,
        "performance_profile_coverage": performance_profile_coverage_ratio >= 1.0,
        "integration_target_coverage": integration_target_coverage_ratio >= 1.0,
        "formal_asset_return_path_coverage": formal_asset_return_path_coverage_ratio >= 1.0,
        "shared_reclaim_point_coverage": shared_reclaim_point_coverage_ratio >= 1.0,
        "calendar_service_coverage": calendar_service_coverage.coverage_ratio >= 1.0,
    }
    freeze_ready = all(gate_statuses.values())
    promotion_lane_readiness_ratio = (
        ready_lane_count / float(len(promotion_statuses)) if promotion_statuses else 1.0
    )
    promotion_ready = promotion_lane_readiness_ratio >= 1.0
    status = (
        "ready"
        if freeze_ready and promotion_ready
        else "ready_with_promotion_blockers"
        if freeze_ready
        else "blocked"
    )
    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_FREEZE_READY"
        if freeze_ready and promotion_ready
        else "HALA_FINANCE_MARKET_DATA_FREEZE_READY_WITH_PROMOTION_BLOCKERS"
        if freeze_ready
        else "HALA_FINANCE_MARKET_DATA_FREEZE_BLOCKED"
    )
    return MarketDataFreezeReadinessReport(
        report_id="market_data_foundation_readiness",
        asset_path=_MARKET_DATA_FOUNDATION_READINESS_ASSET,
        packet=HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET,
        current_stage=MarketDataStage.FOUNDATION_FROZEN,
        promotion_target=MarketDataStage.FIRST_USABLE,
        status=status,
        freeze_ready=freeze_ready,
        promotion_ready=promotion_ready,
        public_capability_count=len(hala_finance_market_data_public_capabilities()),
        internal_validation_capability_count=len(hala_finance_market_data_internal_validation_capabilities()),
        formal_object_count=len(formal_objects),
        workflow_count=len(workflows),
        stage_deliverable_count=len(stage_deliverables),
        acceptance_case_count=len(acceptance_cases),
        public_sample_count=len(public_sample_assets),
        format_contract_count=len(format_contracts),
        performance_profile_count=len(performance_profiles),
        integration_target_count=len(hala_finance_market_data_integration_targets()),
        formal_asset_return_path_count=len(return_paths),
        shared_reclaim_point_count=len(reclaim_points),
        public_capability_coverage_ratio=public_capability_coverage_ratio,
        formal_object_coverage_ratio=formal_object_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        stage_deliverable_coverage_ratio=stage_deliverable_coverage_ratio,
        acceptance_case_coverage_ratio=acceptance_case_coverage_ratio,
        public_sample_coverage_ratio=public_sample_coverage_ratio,
        format_contract_coverage_ratio=format_contract_coverage_ratio,
        performance_profile_coverage_ratio=performance_profile_coverage_ratio,
        integration_target_coverage_ratio=integration_target_coverage_ratio,
        formal_asset_return_path_coverage_ratio=formal_asset_return_path_coverage_ratio,
        shared_reclaim_point_coverage_ratio=shared_reclaim_point_coverage_ratio,
        calendar_service_coverage_ratio=calendar_service_coverage.coverage_ratio,
        promotion_lane_readiness_ratio=promotion_lane_readiness_ratio,
        promotion_blocker_count=len(blocking_items),
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        diagnostic_code=diagnostic_code,
    )


def hala_finance_market_data_freeze_readiness_report_json() -> str:
    report = hala_finance_market_data_freeze_readiness_report()
    return json.dumps(report.to_dict(), ensure_ascii=True, indent=2)


def hala_finance_market_data_first_usable_readiness_report() -> MarketDataFirstUsableReadinessReport:
    foundation_packet = hala_finance_market_data_foundation_packet()
    freeze_report = hala_finance_market_data_freeze_readiness_report()
    first_usable_statuses = tuple(
        status
        for status in foundation_packet.promotion_statuses
        if status.target_stage == MarketDataStage.FIRST_USABLE
    )
    pending_first_usable_promotion_lane_ids = tuple(
        status.lane_id for status in first_usable_statuses if not status.ready_in_current_stage
    )
    ready_first_usable_promotion_lane_count = sum(
        1 for status in first_usable_statuses if status.ready_in_current_stage
    )
    first_usable_bridge_plan_ids = tuple(
        plan.bridge_id
        for plan in foundation_packet.bridge_plans
        if plan.stage_target == MarketDataStage.FIRST_USABLE.value
    )
    blocking_items = []
    if not freeze_report.freeze_ready:
        blocking_items.append("foundation_freeze")
    if pending_first_usable_promotion_lane_ids:
        blocking_items.append("first_usable_promotion_lanes")
    if not first_usable_bridge_plan_ids:
        blocking_items.append("first_usable_bridge_plan")
    ready = not blocking_items
    diagnostic_code = (
        "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READY"
        if ready
        else "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_BLOCKED"
    )
    return MarketDataFirstUsableReadinessReport(
        report_id="market_data_first_usable_readiness",
        asset_path=_MARKET_DATA_FIRST_USABLE_READINESS_ASSET,
        packet=foundation_packet.packet,
        current_stage=foundation_packet.stage,
        target_stage=MarketDataStage.FIRST_USABLE,
        status="ready" if ready else "blocked",
        ready=ready,
        foundation_ready=freeze_report.freeze_ready,
        public_capability_count=len(foundation_packet.public_capabilities),
        internal_validation_capability_count=len(foundation_packet.internal_validation_capabilities),
        workflow_count=len(foundation_packet.workflows),
        integration_target_count=len(foundation_packet.integration_targets),
        first_usable_promotion_lane_count=len(first_usable_statuses),
        ready_first_usable_promotion_lane_count=ready_first_usable_promotion_lane_count,
        pending_first_usable_promotion_lane_ids=pending_first_usable_promotion_lane_ids,
        first_usable_bridge_plan_ids=first_usable_bridge_plan_ids,
        blocking_items=tuple(blocking_items),
        diagnostic_code=diagnostic_code,
    )


def hala_finance_market_data_first_usable_readiness_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_first_usable_readiness_report().to_dict()


def hala_finance_market_data_first_usable_readiness_json() -> str:
    return json.dumps(
        hala_finance_market_data_first_usable_readiness_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_governance_freeze_asset() -> MarketDataGovernanceFreezeAsset:
    capability_commitments = hala_finance_market_data_capability_commitments()
    public_mainline_capabilities = tuple(
        commitment
        for commitment in capability_commitments
        if commitment.commitment == MarketDataCommitmentLevel.PUBLIC_MAINLINE
    )
    internal_validation_capabilities = tuple(
        commitment
        for commitment in capability_commitments
        if commitment.commitment == MarketDataCommitmentLevel.INTERNAL_VALIDATION
    )
    workflow_contracts = hala_finance_market_data_workflow_contracts()
    coordination_contracts = hala_finance_market_data_coordination_contracts()
    promotion_rules = hala_finance_market_data_promotion_rules()
    promotion_statuses = hala_finance_market_data_promotion_statuses()
    formal_asset_return_paths = hala_finance_market_data_formal_asset_return_paths()
    shared_reclaim_points = hala_finance_market_data_reclaim_points()
    bridge_plans = hala_finance_market_data_bridge_plans()
    promotion_ready_lane_ids = tuple(
        status.lane_id for status in promotion_statuses if status.ready_in_current_stage
    )
    pending_promotion_lane_ids = tuple(
        status.lane_id for status in promotion_statuses if not status.ready_in_current_stage
    )
    return MarketDataGovernanceFreezeAsset(
        asset_id="market_data_governance_freeze",
        display_name="Market Data Governance Freeze",
        asset_path=_MARKET_DATA_GOVERNANCE_FREEZE_ASSET,
        current_stage=MarketDataStage.FOUNDATION_FROZEN,
        promotion_target=MarketDataStage.FIRST_USABLE,
        public_mainline_capabilities=public_mainline_capabilities,
        internal_validation_capabilities=internal_validation_capabilities,
        workflow_contracts=workflow_contracts,
        coordination_contracts=coordination_contracts,
        promotion_rules=promotion_rules,
        promotion_statuses=promotion_statuses,
        formal_asset_return_paths=formal_asset_return_paths,
        shared_reclaim_points=shared_reclaim_points,
        bridge_plans=bridge_plans,
        public_mainline_capability_ids=tuple(
            commitment.capability_id for commitment in public_mainline_capabilities
        ),
        internal_validation_capability_ids=tuple(
            commitment.capability_id for commitment in internal_validation_capabilities
        ),
        promotion_ready_lane_ids=promotion_ready_lane_ids,
        pending_promotion_lane_ids=pending_promotion_lane_ids,
        diagnostics=(
            _info(
                "HALA_FINANCE_MARKET_DATA_GOVERNANCE_ASSET_READY",
                "governance freeze asset records public commitments, internal validation lanes, and shared reclaim points for the foundation stage",
                public_mainline_count=len(public_mainline_capabilities),
                internal_validation_count=len(internal_validation_capabilities),
                reclaim_point_count=len(shared_reclaim_points),
            ),
            _info(
                "HALA_FINANCE_MARKET_DATA_GOVERNANCE_PROMOTION_PATHS_READY",
                "promotion timing for missing-value repair, outlier clipping, corporate action adjustment, and curve or surface lanes is frozen for downstream planning",
                ready_lane_count=len(promotion_ready_lane_ids),
                pending_lane_count=len(pending_promotion_lane_ids),
                promotion_target=MarketDataStage.FIRST_USABLE.value,
            ),
        ),
    )


def hala_finance_market_data_governance_freeze_snapshot() -> Dict[str, Any]:
    return hala_finance_market_data_governance_freeze_asset().to_dict()


def hala_finance_market_data_governance_freeze_json() -> str:
    return json.dumps(
        hala_finance_market_data_governance_freeze_snapshot(),
        ensure_ascii=True,
        indent=2,
    )


def hala_finance_market_data_foundation_packet() -> MarketDataFoundationPacket:
    formal_objects = hala_finance_market_data_formal_objects()
    reclaim_points = hala_finance_market_data_reclaim_points()
    workflow_bindings = hala_finance_market_data_workflow_bindings()
    stage_deliverables = hala_finance_market_data_stage_deliverables()
    format_contracts = hala_finance_market_data_format_contracts()
    performance_profiles = hala_finance_market_data_performance_profiles()
    capability_commitments = hala_finance_market_data_capability_commitments()
    coordination_contracts = hala_finance_market_data_coordination_contracts()
    formal_asset_return_paths = hala_finance_market_data_formal_asset_return_paths()
    promotion_rules = hala_finance_market_data_promotion_rules()
    promotion_statuses = hala_finance_market_data_promotion_statuses()
    schedule_examples = hala_finance_market_data_trading_calendar_schedule_examples()
    delivery_coverage = hala_finance_market_data_delivery_coverage()
    trading_calendar_service_coverage = hala_finance_market_data_trading_calendar_service_coverage()
    trading_calendar_schedule_feedback_bundle = (
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle(
            _MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_ANCHOR_DATE
        )
    )
    freeze_readiness_report = hala_finance_market_data_freeze_readiness_report()
    market_data_access_strategy_registry = hala_finance_market_data_access_strategy_registry()
    promotion_readiness_diagnostic = (
        _info(
            "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
            "internal validation lanes remain frozen in the foundation packet, but all promotion rules are satisfied for stage advancement",
            promotion_rule_count=len(promotion_rules),
        )
        if freeze_readiness_report.promotion_ready
        else _warning(
            "HALA_FINANCE_MARKET_DATA_INTERNAL_LANES_NOT_PUBLIC",
            "missing-value repair, outlier clipping, corporate action adjustment, volatility surface interpolation, and yield curve fitting remain internal validation lanes until their promotion rules are satisfied",
            promotion_rule_count=len(promotion_rules),
        )
    )
    diagnostics = (
        _info(
            "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
            "market data object semantics, acceptance samples, and integration interfaces are frozen for the foundation stage",
            formal_objects=len(formal_objects),
        ),
        _info(
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
            "capability commitments, cross-topic coordination contracts, and formal asset return paths are frozen for the foundation stage",
            capability_commitments=len(capability_commitments),
            coordination_contracts=len(coordination_contracts),
            formal_asset_return_paths=len(formal_asset_return_paths),
        ),
        _info(
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
            "the trading calendar service is frozen as a real workflow service across all public lanes",
            covered_workflow_count=len(trading_calendar_service_coverage.covered_workflows),
            public_workflow_count=len(trading_calendar_service_coverage.public_workflows),
            coverage_ratio=trading_calendar_service_coverage.coverage_ratio,
        ),
        _info(
            "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
            "foundation-stage delivery coverage is frozen across function, performance, diagnostics, documentation, templates, and public samples",
            function_count=len(delivery_coverage.function),
            performance_count=len(delivery_coverage.performance),
            documentation_count=len(delivery_coverage.documentation),
            template_count=len(delivery_coverage.template),
            public_sample_count=len(delivery_coverage.public_sample),
        ),
        promotion_readiness_diagnostic,
    )
    return MarketDataFoundationPacket(
        packet=HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET,
        stage=MarketDataStage.FOUNDATION_FROZEN,
        schema_version=HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        version_tag=HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        market_data_directory_asset_path="market_data_directory/catalog_asset",
        public_capabilities=_MARKET_DATA_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES,
        runtime_alignment=_MARKET_DATA_RUNTIME_ALIGNMENT,
        integration_targets=_MARKET_DATA_INTEGRATION_TARGETS,
        reference_profiles=_MARKET_DATA_REFERENCE_PROFILES,
        shared_foundation_alignment=_MARKET_DATA_SHARED_FOUNDATION_ALIGNMENT,
        format_contracts=format_contracts,
        performance_profiles=performance_profiles,
        capability_commitments=capability_commitments,
        coordination_contracts=coordination_contracts,
        reclaim_points=reclaim_points,
        stage_deliverables=stage_deliverables,
        workflow_bindings=workflow_bindings,
        formal_objects=formal_objects,
        workflows=hala_finance_market_data_workflow_contracts(),
        acceptance_suite=hala_finance_market_data_acceptance_suite(),
        template_assets=hala_finance_market_data_template_assets(),
        bridge_plans=hala_finance_market_data_bridge_plans(),
        formal_asset_return_paths=formal_asset_return_paths,
        promotion_rules=promotion_rules,
        promotion_statuses=promotion_statuses,
        delivery_coverage=delivery_coverage,
        freeze_readiness_report=freeze_readiness_report,
        market_data_catalog=hala_finance_market_data_catalog_asset(),
        directory_archive_manifest=hala_finance_market_data_directory_archive_manifest(),
        dataset_access_registry=hala_finance_market_data_dataset_access_registry(),
        market_data_access_strategy_registry=market_data_access_strategy_registry,
        trading_calendar_service=hala_finance_market_data_trading_calendar_service(),
        trading_calendar_service_coverage=trading_calendar_service_coverage,
        trading_calendar_schedule_feedback_bundle=trading_calendar_schedule_feedback_bundle,
        trading_calendar_schedule_examples=schedule_examples,
        yield_curve_panel_warehouse=hala_finance_market_data_yield_curve_panel_warehouse(),
        yield_curve_panel_summary=hala_finance_market_data_yield_curve_panel_diagnostics_summary(),
        factor_library=hala_finance_market_data_factor_library_asset(),
        factor_exposure_report=hala_finance_market_data_exposure_report_sample(),
        factor_exposure_report_summary=hala_finance_market_data_factor_exposure_report_summary(),
        diagnostics=diagnostics,
    )


__all__ = [
    "DatasetAccessGrant",
    "DatasetAccessGrantRegistry",
    "FactorDefinition",
    "FactorExposure",
    "FactorExposureReport",
    "FactorExposureReportSummary",
    "FactorLibraryExposureBundleAsset",
    "FactorLibraryAsset",
    "FactorLibraryTraceBundle",
    "FactorExposureReportTraceBundle",
    "GreeksResultRow",
    "GreeksResultWarehouse",
    "HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET",
    "HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION",
    "HALA_FINANCE_MARKET_DATA_VERSION_TAG",
    "MarketDataAcceptanceCase",
    "MarketDataAcceptanceGate",
    "MarketDataAcceptanceSuite",
    "MarketDataAccessDecision",
    "MarketDataBridgePlan",
    "MarketDataCapabilityCommitment",
    "MarketDataCatalogAsset",
    "MarketDataCatalogComparison",
    "MarketDataCatalogEntry",
    "MarketDataCommitmentLevel",
    "MarketDataCorporateActionAdjustedRow",
    "MarketDataCorporateActionAdjustmentResult",
    "MarketDataCorporateActionAdjustmentSummary",
    "MarketDataCorporateActionEvent",
    "MarketDataCorporateActionPriceRow",
    "MarketDataCoordinationContract",
    "MarketDataAssetSnapshot",
    "MarketDataDeliveryCoverage",
    "MarketDataDirectoryRefreshBundle",
    "MarketDataDirectoryArchiveManifest",
    "MarketDataFoundationAssetValidation",
    "MarketDataFirstUsableReadinessReport",
    "MarketDataFormatContract",
    "MarketDataFreezeReadinessReport",
    "MarketDataGovernanceFreezeAsset",
    "MarketDataFoundationReclaimPoint",
    "MarketDataFormalAssetReturnPath",
    "MarketDataFormalObject",
    "MarketDataFoundationPacket",
    "MarketDataGateDimension",
    "MarketDataMissingValueRepairPolicy",
    "MarketDataMissingValueRepairResult",
    "MarketDataMissingValueRepairSummary",
    "MarketDataOutlierClippingPolicy",
    "MarketDataOutlierClippingResult",
    "MarketDataOutlierClippingSummary",
    "MarketDataPerformanceProfile",
    "MarketDataPromotionStatus",
    "MarketDataPromotionRule",
    "MarketDataStage",
    "MarketDataStageDeliverable",
    "MarketDataTemplateAsset",
    "MarketDataWorkflowAccessProfile",
    "MarketDataWorkflowAccessRequest",
    "MarketDataVolatilitySurfaceInterpolatedRow",
    "MarketDataVolatilitySurfaceInterpolationResult",
    "MarketDataVolatilitySurfaceInterpolationSummary",
    "MarketDataVolatilitySurfaceNode",
    "MarketDataVolatilitySurfaceQuery",
    "MarketDataWorkflowBinding",
    "MarketDataWorkflowContract",
    "MarketDataWorkflowSessionAssetBundle",
    "MarketDataWorkflowSessionBundleArchive",
    "MonteCarloPricingResult",
    "MonteCarloPricingSummary",
    "MonteCarloPricingTaskTicket",
    "PermissionedTickFeatureRow",
    "TradingCalendarRollWindow",
    "TradingCalendarWorkflowSchedule",
    "TradingCalendarScheduleFeedbackBundle",
    "TradingCalendarService",
    "TradingCalendarServiceCoverage",
    "TradingCalendarSession",
    "MarketDataYieldCurveFittedRow",
    "MarketDataYieldCurveFittingQuery",
    "MarketDataYieldCurveFittingQuote",
    "MarketDataYieldCurveFittingResult",
    "MarketDataYieldCurveFittingSummary",
    "YieldCurvePanelDiagnosticsSummary",
    "YieldCurvePanelTraceBundle",
    "YieldCurvePanelVersion",
    "YieldCurvePanelWarehouse",
    "hala_finance_market_data_acceptance_case_find",
    "hala_finance_market_data_acceptance_cases",
    "hala_finance_market_data_acceptance_gate_find",
    "hala_finance_market_data_acceptance_gates",
    "hala_finance_market_data_acceptance_suite",
    "hala_finance_market_data_bridge_plans",
    "hala_finance_market_data_bridge_plan_find",
    "hala_finance_market_data_catalog_asset",
    "hala_finance_market_data_catalog_asset_json",
    "hala_finance_market_data_catalog_compare",
    "hala_finance_market_data_catalog_entry_find",
    "hala_finance_market_data_catalog_entries",
    "hala_finance_market_data_catalog_entries_for_data_kind",
    "hala_finance_market_data_catalog_entries_for_format",
    "hala_finance_market_data_catalog_entries_for_permission",
    "hala_finance_market_data_catalog_entries_for_workflow",
    "hala_finance_market_data_capability_commitment_find",
    "hala_finance_market_data_capability_commitments",
    "hala_finance_market_data_coordination_contract_find",
    "hala_finance_market_data_coordination_contracts",
    "hala_finance_market_data_corporate_action_adjusted_reference_sample",
    "hala_finance_market_data_corporate_action_adjusted_sample",
    "hala_finance_market_data_corporate_action_adjustment",
    "hala_finance_market_data_corporate_action_adjustment_benchmark_json",
    "hala_finance_market_data_corporate_action_adjustment_benchmark_snapshot",
    "hala_finance_market_data_corporate_action_event_find",
    "hala_finance_market_data_corporate_action_events",
    "hala_finance_market_data_corporate_action_price_sample",
    "hala_finance_market_data_asset_document",
    "hala_finance_market_data_asset_document_read",
    "hala_finance_market_data_asset_snapshot_by_path",
    "hala_finance_market_data_asset_snapshot_by_source_path",
    "hala_finance_market_data_asset_snapshot_find",
    "hala_finance_market_data_asset_snapshots",
    "hala_finance_market_data_asset_sync_status",
    "hala_finance_market_data_directory_archive_manifest",
    "hala_finance_market_data_directory_archive_manifest_json",
    "hala_finance_market_data_directory_asset",
    "hala_finance_market_data_directory_refresh_bundle_asset",
    "hala_finance_market_data_directory_refresh_bundle_json",
    "hala_finance_market_data_directory_refresh_bundle_snapshot",
    "hala_finance_market_data_dataset_access_grant_find",
    "hala_finance_market_data_dataset_access_grants",
    "hala_finance_market_data_dataset_access_registry",
    "hala_finance_market_data_dataset_access_registry_json",
    "hala_finance_market_data_access_strategy_contract_find",
    "hala_finance_market_data_access_strategy_contract_for_workflow_role",
    "hala_finance_market_data_access_strategy_contracts",
    "hala_finance_market_data_access_strategy_registry",
    "hala_finance_market_data_access_strategy_registry_json",
    "hala_finance_market_data_access_strategy_registry_snapshot",
    "hala_finance_market_data_delivery_coverage",
    "hala_finance_market_data_exposure_report_sample",
    "hala_finance_market_data_factor_definition_find",
    "hala_finance_market_data_factor_definitions",
    "hala_finance_market_data_factor_library_exposure_bundle_asset",
    "hala_finance_market_data_factor_library_exposure_bundle_json",
    "hala_finance_market_data_factor_library_exposure_bundle_snapshot",
    "hala_finance_market_data_factor_library_asset_json",
    "hala_finance_market_data_factor_library_asset_snapshot",
    "hala_finance_market_data_factor_exposure_report_find",
    "hala_finance_market_data_factor_exposure_report_json",
    "hala_finance_market_data_factor_exposure_report_on_or_before",
    "hala_finance_market_data_factor_exposure_reports",
    "hala_finance_market_data_factor_exposure_report_snapshot",
    "hala_finance_market_data_factor_exposure_report_trace_bundle_asset",
    "hala_finance_market_data_factor_exposure_report_trace_bundle_json",
    "hala_finance_market_data_factor_exposure_report_trace_bundle_snapshot",
    "hala_finance_market_data_factor_exposures",
    "hala_finance_market_data_factor_exposure_find",
    "hala_finance_market_data_factor_exposure_report_summary",
    "hala_finance_market_data_foundation_asset_validation",
    "hala_finance_market_data_foundation_asset_validation_json",
    "hala_finance_market_data_factor_library_asset",
    "hala_finance_market_data_factor_library_trace_bundle_asset",
    "hala_finance_market_data_factor_library_trace_bundle_json",
    "hala_finance_market_data_factor_library_trace_bundle_snapshot",
    "hala_finance_market_data_first_usable_readiness_json",
    "hala_finance_market_data_first_usable_readiness_report",
    "hala_finance_market_data_first_usable_readiness_snapshot",
    "hala_finance_market_data_freeze_readiness_report",
    "hala_finance_market_data_freeze_readiness_report_json",
    "hala_finance_market_data_governance_freeze_asset",
    "hala_finance_market_data_governance_freeze_json",
    "hala_finance_market_data_governance_freeze_snapshot",
    "hala_finance_market_data_greeks_result_rows",
    "hala_finance_market_data_greeks_result_warehouse",
    "hala_finance_market_data_greeks_result_warehouse_json",
    "hala_finance_market_data_greeks_result_warehouse_snapshot",
    "hala_finance_market_data_formal_object_find",
    "hala_finance_market_data_formal_objects",
    "hala_finance_market_data_foundation_json",
    "hala_finance_market_data_foundation_packet_diagnostic_find",
    "hala_finance_market_data_foundation_packet_diagnostics",
    "hala_finance_market_data_foundation_packet",
    "hala_finance_market_data_foundation_snapshot",
    "hala_finance_market_data_integration_targets",
    "hala_finance_market_data_internal_validation_capabilities",
    "hala_finance_market_data_missing_value_repair",
    "hala_finance_market_data_missing_value_repair_policies",
    "hala_finance_market_data_missing_value_repair_sample",
    "hala_finance_market_data_monte_carlo_pricing_benchmark_json",
    "hala_finance_market_data_monte_carlo_pricing_benchmark_snapshot",
    "hala_finance_market_data_monte_carlo_pricing_sample",
    "hala_finance_market_data_monte_carlo_pricing_task_ticket",
    "hala_finance_market_data_outlier_clipping",
    "hala_finance_market_data_outlier_clipping_policies",
    "hala_finance_market_data_outlier_clipping_input_sample",
    "hala_finance_market_data_outlier_clipping_sample",
    "hala_finance_market_data_volatility_surface_interpolation_benchmark_json",
    "hala_finance_market_data_volatility_surface_interpolation_benchmark_snapshot",
    "hala_finance_market_data_volatility_surface_nodes",
    "hala_finance_market_data_volatility_surface_query_sample",
    "hala_finance_market_data_volatility_surface_interpolated_reference_sample",
    "hala_finance_market_data_volatility_surface_interpolation",
    "hala_finance_market_data_volatility_surface_interpolation_sample",
    "hala_finance_market_data_promotion_statuses",
    "hala_finance_market_data_promotion_status_find",
    "hala_finance_market_data_promotion_rules",
    "hala_finance_market_data_promotion_rule_find",
    "hala_finance_market_data_permissioned_tick_feature_sample",
    "hala_finance_market_data_public_capabilities",
    "hala_finance_market_data_format_contracts",
    "hala_finance_market_data_format_contract_find",
    "hala_finance_market_data_performance_profiles",
    "hala_finance_market_data_performance_profile_find",
    "hala_finance_market_data_formal_asset_return_path_find",
    "hala_finance_market_data_formal_asset_return_paths",
    "hala_finance_market_data_reclaim_points",
    "hala_finance_market_data_reclaim_point_find",
    "hala_finance_market_data_reference_profiles",
    "hala_finance_market_data_request_access",
    "hala_finance_market_data_runtime_alignment",
    "hala_finance_market_data_shared_foundation_alignment",
    "hala_finance_market_data_stage_deliverables",
    "hala_finance_market_data_stage_deliverable_find",
    "hala_finance_market_data_template_asset_find",
    "hala_finance_market_data_template_assets",
    "hala_finance_market_data_trading_calendar_is_session",
    "hala_finance_market_data_trading_calendar_roll_window",
    "hala_finance_market_data_trading_calendar_schedule_examples",
    "hala_finance_market_data_trading_calendar_schedule",
    "hala_finance_market_data_trading_calendar_schedule_all",
    "hala_finance_market_data_trading_calendar_schedule_feedback_bundle",
    "hala_finance_market_data_trading_calendar_schedule_feedback_bundle_json",
    "hala_finance_market_data_trading_calendar_session_find",
    "hala_finance_market_data_trading_calendar_session_span",
    "hala_finance_market_data_trading_calendar_sessions",
    "hala_finance_market_data_trading_calendar_service",
    "hala_finance_market_data_trading_calendar_service_coverage",
    "hala_finance_market_data_workflow_access_profile_find",
    "hala_finance_market_data_workflow_access_profiles",
    "hala_finance_market_data_workflow_bindings",
    "hala_finance_market_data_workflow_binding_find",
    "hala_finance_market_data_workflow_binding_for_workflow",
    "hala_finance_market_data_workflow_contract_find",
    "hala_finance_market_data_workflow_contracts",
    "hala_finance_market_data_workflow_entry_ids",
    "hala_finance_market_data_workflow_session_bundle_archive",
    "hala_finance_market_data_workflow_session_bundle_archive_find",
    "hala_finance_market_data_workflow_session_bundle_archive_json",
    "hala_finance_market_data_workflow_session_asset_bundle",
    "hala_finance_market_data_workflow_session_asset_bundle_json",
    "hala_finance_market_data_yield_curve_fitted_reference_sample",
    "hala_finance_market_data_yield_curve_fitting_bridge_evaluation",
    "hala_finance_market_data_yield_curve_fitting_bridge_sample",
    "hala_finance_market_data_yield_curve_fitting_bridge_validation_json",
    "hala_finance_market_data_yield_curve_fitting_bridge_validation_snapshot",
    "hala_finance_market_data_yield_curve_fitting_query_sample",
    "hala_finance_market_data_yield_curve_fitting_quotes",
    "hala_finance_market_data_yield_curve_panel_diagnostics_summary",
    "hala_finance_market_data_yield_curve_panel_trace_bundle_asset",
    "hala_finance_market_data_yield_curve_panel_trace_bundle_json",
    "hala_finance_market_data_yield_curve_panel_trace_bundle_snapshot",
    "hala_finance_market_data_yield_curve_panel_warehouse_json",
    "hala_finance_market_data_yield_curve_panel_warehouse_snapshot",
    "hala_finance_market_data_yield_curve_panel_warehouse_archives_format",
    "hala_finance_market_data_yield_curve_panel_version_find",
    "hala_finance_market_data_yield_curve_panel_version_on_or_before",
    "hala_finance_market_data_yield_curve_panel_versions_for_diagnostic_status",
    "hala_finance_market_data_yield_curve_panel_versions_for_storage_layout",
    "hala_finance_market_data_yield_curve_panel_versions",
    "hala_finance_market_data_yield_curve_panel_warehouse",
]
