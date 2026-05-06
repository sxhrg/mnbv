"""Formal sequences, series, and convergence-control foundation assets."""
from __future__ import annotations
from . import series_foundation_impl as _impl
HALA_SERIES_FOUNDATION_PACKET = _impl.HALA_SERIES_FOUNDATION_PACKET
HALA_SERIES_SCHEMA_VERSION = _impl.HALA_SERIES_SCHEMA_VERSION
HALA_SERIES_VERSION_TAG = _impl.HALA_SERIES_VERSION_TAG
AccelerationStrategyRecord = _impl.AccelerationStrategyRecord
ConvergenceCriterionCard = _impl.ConvergenceCriterionCard
SeriesAcceptanceAxis = _impl.SeriesAcceptanceAxis
SeriesAcceptanceGate = _impl.SeriesAcceptanceGate
SeriesAcceptanceReport = _impl.SeriesAcceptanceReport
SeriesFormalObject = _impl.SeriesFormalObject
SeriesFoundationPacket = _impl.SeriesFoundationPacket
SeriesGateDimension = _impl.SeriesGateDimension
SeriesGateResult = _impl.SeriesGateResult
SeriesParameterScanReplaySnapshot = _impl.SeriesParameterScanReplaySnapshot
SeriesParameterScanSnapshot = _impl.SeriesParameterScanSnapshot
SeriesProjectEngineeringPackage = _impl.SeriesProjectEngineeringPackage
SeriesReportArchive = _impl.SeriesReportArchive
SeriesResultObjectPack = _impl.SeriesResultObjectPack
SeriesScenarioSample = _impl.SeriesScenarioSample
SeriesStage = _impl.SeriesStage
SeriesTemplateAsset = _impl.SeriesTemplateAsset
SeriesTermCache = _impl.SeriesTermCache
SeriesTermCacheRecord = _impl.SeriesTermCacheRecord
SeriesWorkspaceEntry = _impl.SeriesWorkspaceEntry
TruncationErrorDescription = _impl.TruncationErrorDescription

def series_acceptance_axes(): return _impl.series_acceptance_axes()
def series_acceptance_gates(): return _impl.series_acceptance_gates()
def series_acceptance_report(): return _impl.series_acceptance_report()
def series_acceptance_report_document(): return _impl.series_acceptance_report_document()
def series_asset_documents(): return _impl.series_asset_documents()
def series_formal_objects(): return _impl.series_formal_objects()
def series_foundation_asset_document(): return _impl.series_foundation_asset_document()
def series_foundation_contract_document(): return _impl.series_foundation_contract_document()
def series_foundation_manifest(): return _impl.series_foundation_manifest()
def series_foundation_packet(): return _impl.series_foundation_packet()
def series_parameter_scan_snapshot(): return _impl.series_parameter_scan_snapshot()
def series_parameter_scan_snapshot_document(): return _impl.series_parameter_scan_snapshot_document()
def series_project_engineering_package(): return _impl.series_project_engineering_package()
def series_project_engineering_package_document(): return _impl.series_project_engineering_package_document()
def series_public_samples(): return _impl.series_public_samples()
def series_public_samples_document(): return _impl.series_public_samples_document()
def series_report_archive(): return _impl.series_report_archive()
def series_report_archive_document(): return _impl.series_report_archive_document()
def series_result_object_pack(): return _impl.series_result_object_pack()
def series_result_object_pack_document(): return _impl.series_result_object_pack_document()
def series_template_assets(): return _impl.series_template_assets()
def series_template_bundle_document(): return _impl.series_template_bundle_document()
def series_workspace_entry(): return _impl.series_workspace_entry()
def series_workspace_entry_document(): return _impl.series_workspace_entry_document()
def series_write_asset(path, value, *, indent=2): return _impl.series_write_asset(path, value, indent=indent)
def series_write_foundation_assets(root=None, *, indent=2): return _impl.series_write_foundation_assets(root=root, indent=indent)
__all__ = _impl.__all__
