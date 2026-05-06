import json
import math
from pathlib import Path

import hala.stats as stats
import hala.stats._foundation as foundation
import pytest

from hala.stats import (
    acceptance_case,
    acceptance_cases,
    acceptance_gate,
    acceptance_gates,
    acceptance_suite,
    acceptance_suite_definition,
    bridge_plan,
    bridge_plans,
    capability_commitment,
    capability_commitments,
    capability_commitment_contract,
    external_reference_exit_plan,
    formal_object,
    formal_objects,
    foundation_backflow_contract,
    foundation_backflow_targets,
    foundation_asset_bundle,
    foundation_freeze_ready,
    foundation_manifest,
    foundation_native_bridge_status,
    foundation_packet,
    foundation_stage_checklist,
    biweight_midvariance,
    internal_acceptance_cases,
    internal_acceptance_gates,
    internal_acceptance_suite,
    internal_acceptance_suite_definition,
    internal_foundation_asset_registry,
    internal_foundation_manifest,
    internal_foundation_packet,
    internal_foundation_stage_checklist,
    internal_performance_profiles,
    internal_sample_case_assets,
    internal_stage_deliverables,
    internal_template_assets,
    internal_template_payloads,
    internal_workspace_entry,
    hala_stats_acceptance_case,
    hala_stats_bridge_plans,
    hala_stats_bridge_plan,
    hala_stats_capability_commitment,
    hala_stats_capability_commitments,
    hala_stats_acceptance_cases,
    hala_stats_acceptance_gate,
    hala_stats_acceptance_gates,
    hala_stats_capability_commitment_contract,
    hala_stats_acceptance_suite,
    hala_stats_acceptance_suite_definition,
    hala_stats_foundation_backflow_contract,
    hala_stats_foundation_backflow_targets,
    hala_stats_external_reference_exit_plan,
    hala_stats_foundation_freeze_ready,
    hala_stats_formal_object,
    hala_stats_foundation_manifest,
    hala_stats_foundation_native_bridge_status,
    hala_stats_foundation_packet,
    hala_stats_internal_frozen_asset_bundle,
    hala_stats_internal_foundation_stage_checklist,
    hala_stats_internal_foundation_packet,
    hala_stats_internal_foundation_manifest,
    hala_stats_internal_sample_packages,
    hala_stats_performance_profiles,
    hala_stats_public_sample_package,
    hala_stats_public_sample_packages,
    hala_stats_result_object_asset_bundle,
    hala_stats_workflow_entry_asset_bundle,
    hala_stats_result_object_package_contract,
    hala_stats_sample_case_assets,
    hala_stats_shared_foundation_reuse_points,
    hala_stats_stage_deliverable,
    hala_stats_stage_deliverables,
    hala_stats_template_asset,
    hala_stats_template_assets,
    hala_stats_template_payloads,
    hala_stats_workflow_contract,
    hala_stats_workflow_contracts,
    internal_foundation_asset_bundle,
    internal_sample_packages,
    hala_stats_workspace_entry,
    performance_profiles,
    public_sample_package,
    public_sample_packages,
    qn_scale,
    result_package_contract,
    sample_case_assets,
    shared_foundation_reuse_points,
    sn_scale,
    stage_deliverable,
    stage_deliverables,
    template_asset,
    template_assets,
    template_payloads,
    workflow_contract,
    workflow_contracts,
    workspace_entry,
    workflow_entry_asset_bundle,
    winsorized_mean,
    write_internal_foundation_assets,
    write_result_package_assets,
    write_workflow_entry_assets,
)


def _resource_json(relative_path: str):
    resource_root = Path(__file__).resolve().parents[3] / "rsrc"
    with (resource_root / relative_path).open("r", encoding="utf-8") as handle:
        return json.load(handle)


def test_friendly_result_package_contract_matches_canonical_builder():
    assert result_package_contract() == hala_stats_result_object_package_contract()


def test_friendly_capability_commitment_contract_matches_canonical_builder():
    assert capability_commitment_contract() == hala_stats_capability_commitment_contract()


def test_friendly_foundation_backflow_contract_matches_canonical_builder():
    assert foundation_backflow_contract() == hala_stats_foundation_backflow_contract()


def test_friendly_foundation_native_bridge_status_matches_canonical_builder():
    assert foundation_native_bridge_status() == hala_stats_foundation_native_bridge_status()


def test_foundation_native_bridge_status_reports_low_level_assisted_summary_object(monkeypatch):
    class FakeLib:
        hala_array_from_data = object()
        hala_array_decref = object()
        hala_mean_all = object()
        hala_median = object()
        hala_percentile = object()
        hala_skewness = object()
        hala_kurtosis = object()
        _hala_stats_foundation_available = {}

    monkeypatch.setattr(foundation, "_stats_foundation_native_lib", lambda: FakeLib())

    status = foundation.hala_stats_foundation_native_bridge_status()

    assert status["composite_bridge_ready"] is False
    assert status["low_level_assisted_formal_objects"]["statistical_summary_object"] is True
    assert "statistical_summary_object" in status["available_low_level_assisted_formal_objects"]
    assert "robust_metrics_table" in status["missing_low_level_assisted_formal_objects"]
    assert status["composite_backed_formal_objects"]["statistical_summary_object"] is False
    assert "statistical_summary_object" in status["missing_composite_backed_formal_objects"]


def test_foundation_native_bridge_status_tracks_full_composite_formal_object_coverage(monkeypatch):
    class FakeLib:
        hala_array_from_data = object()
        hala_array_decref = object()
        _hala_stats_foundation_available = {
            "summary": True,
            "weighted_summary": True,
            "robust_metrics": True,
            "distribution_compare": True,
            "outlier_iqr": True,
            "outlier_zscore": True,
            "outlier_modified_zscore": True,
            "outlier_grubbs": True,
            "outlier_free": True,
        }

    monkeypatch.setattr(foundation, "_stats_foundation_native_lib", lambda: FakeLib())

    status = foundation.hala_stats_foundation_native_bridge_status()

    assert status["composite_bridge_ready"] is True
    assert status["available_composite_backed_formal_objects"] == [
        "statistical_summary_object",
        "robust_metrics_table",
        "distribution_compare_card",
        "outlier_sample_record",
    ]
    assert status["missing_composite_backed_formal_objects"] == []
    assert (
        status["composite_formal_object_bridge_coverage"]["statistical_summary_object"][
            "required_capabilities"
        ]
        == ["summary", "weighted_summary"]
    )
    assert (
        status["composite_formal_object_bridge_coverage"]["outlier_sample_record"][
            "required_capabilities"
        ]
        == [
            "outlier_iqr",
            "outlier_zscore",
            "outlier_modified_zscore",
            "outlier_grubbs",
            "outlier_free",
        ]
    )


def test_foundation_native_bridge_status_does_not_overclaim_partial_composite_object_support(
    monkeypatch,
):
    class FakeLib:
        hala_array_from_data = object()
        hala_array_decref = object()
        _hala_stats_foundation_available = {
            "summary": True,
            "weighted_summary": False,
            "robust_metrics": True,
            "distribution_compare": True,
            "outlier_iqr": True,
            "outlier_zscore": True,
            "outlier_modified_zscore": True,
            "outlier_grubbs": False,
            "outlier_free": True,
        }

    monkeypatch.setattr(foundation, "_stats_foundation_native_lib", lambda: FakeLib())

    status = foundation.hala_stats_foundation_native_bridge_status()

    assert status["composite_bridge_ready"] is False
    assert status["composite_backed_formal_objects"]["statistical_summary_object"] is False
    assert status["composite_backed_formal_objects"]["robust_metrics_table"] is True
    assert status["composite_backed_formal_objects"]["distribution_compare_card"] is True
    assert status["composite_backed_formal_objects"]["outlier_sample_record"] is False
    assert "statistical_summary_object" in status["missing_composite_backed_formal_objects"]
    assert "outlier_sample_record" in status["missing_composite_backed_formal_objects"]


def test_friendly_external_reference_exit_plan_matches_canonical_builder_and_bundle():
    plan = external_reference_exit_plan()
    assert plan == hala_stats_external_reference_exit_plan()
    assert plan == foundation_asset_bundle()["bridge_plans/external_reference_exit.json"]


def test_friendly_foundation_manifest_matches_canonical_builder_and_bundle():
    manifest = foundation_manifest()
    assert manifest == hala_stats_foundation_manifest()
    assert manifest == foundation_asset_bundle()["assets/stats_foundation_freeze.json"]


def test_friendly_foundation_manifest_can_include_internal_assets():
    assert foundation_manifest(public_only=False) == hala_stats_internal_foundation_manifest()


def test_friendly_foundation_packet_matches_canonical_builders():
    public_packet = foundation_packet()
    internal_packet = foundation_packet(public_only=False)

    assert public_packet.to_dict() == hala_stats_foundation_packet().to_dict()
    assert internal_packet.to_dict() == hala_stats_internal_foundation_packet().to_dict()
    assert public_packet.packet == internal_packet.packet
    assert public_packet.schema_version == internal_packet.schema_version


def test_dedicated_internal_foundation_aliases_match_canonical_builders():
    assert internal_foundation_manifest() == hala_stats_internal_foundation_manifest()
    assert internal_foundation_packet().to_dict() == hala_stats_internal_foundation_packet().to_dict()
    assert internal_foundation_stage_checklist().to_dict() == (
        hala_stats_internal_foundation_stage_checklist().to_dict()
    )
    assert internal_foundation_asset_registry() == foundation.hala_stats_internal_frozen_asset_registry()
    assert internal_performance_profiles() == hala_stats_performance_profiles()


def test_friendly_performance_profiles_default_to_public_only():
    profiles = performance_profiles()
    assert profiles == {
        path: payload
        for path, payload in hala_stats_performance_profiles().items()
        if path != "performance_profiles/hardware_promotion_evaluation.json"
    }


def test_friendly_performance_profiles_can_include_internal_assets():
    assert performance_profiles(public_only=False) == hala_stats_performance_profiles()
    assert internal_performance_profiles() == performance_profiles(public_only=False)


def test_foundation_stage_checklist_is_part_of_low_level_and_public_export_contracts():
    assert "HALA_STATS_STAGE_CHECKLIST_PACKET" in foundation.__all__
    assert "HALA_STATS_STAGE_CHECKLIST_ASSET_PATH" in foundation.__all__
    assert "StatsFoundationStageChecklist" in foundation.__all__
    assert "hala_stats_foundation_stage_checklist" in foundation.__all__

    contract = stats._stats_public_contract()
    assert contract["foundation_packet_export"] == "foundation_packet"
    assert contract["foundation_native_bridge_export"] == "foundation_native_bridge_status"
    assert contract["external_reference_exit_plan_export"] == "external_reference_exit_plan"
    assert contract["foundation_backflow_contract_export"] == "foundation_backflow_contract"
    assert contract["foundation_stage_checklist_export"] == "foundation_stage_checklist"
    assert "StatsFoundationStageChecklist" in contract["frozen_result_object_exports"]
    assert "foundation_packet" in contract["frozen_result_object_exports"]
    assert "foundation_native_bridge_status" in contract["frozen_result_object_exports"]
    assert "external_reference_exit_plan" in contract["frozen_result_object_exports"]
    assert "foundation_backflow_contract" in contract["frozen_result_object_exports"]
    assert "foundation_stage_checklist" in contract["frozen_result_object_exports"]
    assert "hala_stats_foundation_stage_checklist" in contract["frozen_result_object_exports"]


def test_friendly_foundation_stage_checklist_can_include_internal_validation_assets():
    assert foundation_stage_checklist() == foundation.hala_stats_foundation_stage_checklist()
    assert (
        foundation_stage_checklist(public_only=False)
        == hala_stats_internal_foundation_stage_checklist()
    )


def test_friendly_acceptance_metadata_exports_honor_public_filters():
    assert [gate.to_dict() for gate in acceptance_gates()] == [
        gate.to_dict()
        for gate in hala_stats_acceptance_suite_definition(public_only=True).gates
    ]
    assert [gate.to_dict() for gate in acceptance_gates(public_only=False)] == [
        gate.to_dict() for gate in hala_stats_acceptance_gates()
    ]

    assert [case.to_dict() for case in acceptance_cases()] == [
        case.to_dict() for case in hala_stats_acceptance_cases(public_only=True)
    ]
    assert [case.to_dict() for case in acceptance_cases(public_only=False)] == [
        case.to_dict() for case in hala_stats_acceptance_cases(public_only=False)
    ]

    assert acceptance_suite_definition().to_dict() == (
        hala_stats_acceptance_suite_definition(public_only=True).to_dict()
    )
    assert acceptance_suite_definition(public_only=False).to_dict() == (
        hala_stats_acceptance_suite_definition(public_only=False).to_dict()
    )


def test_friendly_internal_acceptance_metadata_exports_match_canonical_builders():
    assert [gate.to_dict() for gate in internal_acceptance_gates()] == [
        gate.to_dict() for gate in hala_stats_acceptance_gates()
    ]
    assert [case.to_dict() for case in internal_acceptance_cases()] == [
        case.to_dict() for case in hala_stats_acceptance_cases(public_only=False)
    ]
    assert internal_acceptance_suite_definition().to_dict() == (
        hala_stats_acceptance_suite_definition(public_only=False).to_dict()
    )


def test_friendly_foundation_metadata_exports_match_canonical_builders():
    assert foundation_freeze_ready() == hala_stats_foundation_freeze_ready()
    assert formal_objects() == foundation.hala_stats_formal_objects()
    assert workflow_contracts() == hala_stats_workflow_contracts()
    assert bridge_plans() == hala_stats_bridge_plans()
    assert capability_commitments() == hala_stats_capability_commitments()
    assert shared_foundation_reuse_points() == hala_stats_shared_foundation_reuse_points()
    assert foundation_backflow_targets() == hala_stats_foundation_backflow_targets()


def test_friendly_template_deliverable_and_sample_exports_honor_public_filters():
    assert template_assets() == hala_stats_foundation_packet().template_assets
    assert template_assets(public_only=False) == hala_stats_internal_foundation_packet().template_assets
    assert [item.to_dict() for item in internal_template_assets()] == [
        item.to_dict() for item in hala_stats_internal_foundation_packet().template_assets
    ]

    assert template_payloads() == hala_stats_template_payloads(public_only=True)
    assert template_payloads(public_only=False) == hala_stats_template_payloads(public_only=False)
    assert internal_template_payloads() == hala_stats_template_payloads(public_only=False)

    assert stage_deliverables() == hala_stats_foundation_packet().stage_deliverables
    assert stage_deliverables(public_only=False) == hala_stats_internal_foundation_packet().stage_deliverables
    assert [item.to_dict() for item in internal_stage_deliverables()] == [
        item.to_dict() for item in hala_stats_internal_foundation_packet().stage_deliverables
    ]

    assert [item.to_dict() for item in public_sample_packages()] == [
        item.to_dict() for item in hala_stats_public_sample_packages()
    ]
    assert [item.to_dict() for item in internal_sample_packages()] == [
        item.to_dict() for item in hala_stats_internal_sample_packages()
    ]
    assert sample_case_assets() == hala_stats_sample_case_assets(public_only=True)
    assert sample_case_assets(public_only=False) == hala_stats_sample_case_assets(public_only=False)
    assert internal_sample_case_assets() == hala_stats_sample_case_assets(public_only=False)
    assert internal_foundation_asset_bundle() == hala_stats_internal_frozen_asset_bundle()


def test_direct_metadata_lookup_helpers_resolve_frozen_foundation_entries():
    gate = acceptance_gates()[0]
    case = acceptance_cases()[0]
    formal = formal_objects()[0]
    workflow = workflow_contracts()[0]
    template = template_assets()[0]
    deliverable = stage_deliverables()[0]
    bridge = bridge_plans()[0]
    commitment = capability_commitments()[0]
    sample = public_sample_packages()[0]

    assert acceptance_gate(gate.gate_id) == gate
    assert hala_stats_acceptance_gate(gate.gate_id, public_only=True) == gate
    assert acceptance_gate("missing_gate") is None
    assert hala_stats_acceptance_gate("missing_gate", public_only=True) is None

    assert acceptance_case(case.case_id) == case
    assert hala_stats_acceptance_case(case.case_id, public_only=True) == case
    assert acceptance_case("missing_case") is None
    assert hala_stats_acceptance_case("missing_case", public_only=True) is None

    assert formal_object(formal.object_id) == formal
    assert hala_stats_formal_object(formal.object_id) == formal
    assert formal_object("missing_formal_object") is None
    assert hala_stats_formal_object("missing_formal_object") is None

    assert workflow_contract(workflow.workflow_id) == workflow
    assert hala_stats_workflow_contract(workflow.workflow_id) == workflow
    assert workflow_contract("missing_workflow") is None
    assert hala_stats_workflow_contract("missing_workflow") is None

    assert template_asset(template.template_id) == template
    assert hala_stats_template_asset(template.template_id) == template
    assert template_asset("missing_template") is None
    assert hala_stats_template_asset("missing_template") is None

    assert stage_deliverable(deliverable.deliverable_id) == deliverable
    assert hala_stats_stage_deliverable(deliverable.deliverable_id) == deliverable
    assert stage_deliverable("missing_deliverable") is None
    assert hala_stats_stage_deliverable("missing_deliverable") is None

    assert bridge_plan(bridge.bridge_id) == bridge
    assert hala_stats_bridge_plan(bridge.bridge_id) == bridge
    assert bridge_plan("missing_bridge") is None
    assert hala_stats_bridge_plan("missing_bridge") is None

    assert capability_commitment(commitment.capability_id) == commitment
    assert hala_stats_capability_commitment(commitment.capability_id) == commitment
    assert capability_commitment("missing_commitment") is None
    assert hala_stats_capability_commitment("missing_commitment") is None

    assert public_sample_package(sample.sample_id) == sample
    assert hala_stats_public_sample_package(sample.sample_id) == sample
    assert public_sample_package("missing_sample") is None
    assert hala_stats_public_sample_package("missing_sample") is None


def test_public_contract_advertises_foundation_metadata_exports():
    contract = stats._stats_public_contract()
    assert contract["foundation_freeze_ready_export"] == "foundation_freeze_ready"
    assert contract["formal_objects_export"] == "formal_objects"
    assert contract["formal_object_export"] == "formal_object"
    assert contract["workflow_contracts_export"] == "workflow_contracts"
    assert contract["workflow_contract_export"] == "workflow_contract"
    assert contract["acceptance_gates_export"] == "acceptance_gates"
    assert contract["acceptance_gate_export"] == "acceptance_gate"
    assert contract["acceptance_cases_export"] == "acceptance_cases"
    assert contract["acceptance_case_export"] == "acceptance_case"
    assert contract["acceptance_suite_definition_export"] == "acceptance_suite_definition"
    assert contract["internal_acceptance_gates_export"] == "internal_acceptance_gates"
    assert contract["internal_acceptance_cases_export"] == "internal_acceptance_cases"
    assert (
        contract["internal_acceptance_suite_definition_export"]
        == "internal_acceptance_suite_definition"
    )
    assert contract["internal_acceptance_suite_entry_export"] == "internal_acceptance_suite"
    assert contract["template_assets_export"] == "template_assets"
    assert contract["template_asset_export"] == "template_asset"
    assert contract["internal_template_assets_export"] == "internal_template_assets"
    assert contract["template_payloads_export"] == "template_payloads"
    assert contract["internal_template_payloads_export"] == "internal_template_payloads"
    assert contract["stage_deliverables_export"] == "stage_deliverables"
    assert contract["stage_deliverable_export"] == "stage_deliverable"
    assert contract["internal_stage_deliverables_export"] == "internal_stage_deliverables"
    assert contract["bridge_plans_export"] == "bridge_plans"
    assert contract["bridge_plan_export"] == "bridge_plan"
    assert contract["capability_commitments_export"] == "capability_commitments"
    assert contract["capability_commitment_export"] == "capability_commitment"
    assert contract["shared_foundation_reuse_points_export"] == "shared_foundation_reuse_points"
    assert contract["foundation_backflow_targets_export"] == "foundation_backflow_targets"
    assert contract["public_sample_packages_export"] == "public_sample_packages"
    assert contract["public_sample_package_export"] == "public_sample_package"
    assert contract["internal_sample_packages_export"] == "internal_sample_packages"
    assert (
        contract["internal_foundation_performance_profiles_export"]
        == "internal_performance_profiles"
    )
    assert contract["internal_foundation_asset_bundle_export"] == "internal_foundation_asset_bundle"
    assert contract["internal_foundation_asset_writer_export"] == "write_internal_foundation_assets"
    assert contract["internal_workspace_entry_export"] == "internal_workspace_entry"
    assert contract["workflow_entry_asset_bundle_export"] == "workflow_entry_asset_bundle"
    assert contract["workflow_entry_asset_writer_export"] == "write_workflow_entry_assets"
    assert contract["sample_case_assets_export"] == "sample_case_assets"
    assert contract["internal_sample_case_assets_export"] == "internal_sample_case_assets"
    assert "formal_object" in contract["stable_public_exports"]
    assert "workflow_contract" in contract["stable_public_exports"]
    assert "acceptance_gate" in contract["stable_public_exports"]
    assert "acceptance_case" in contract["stable_public_exports"]
    assert "workflow_entry_asset_bundle" in contract["stable_public_exports"]
    assert "write_workflow_entry_assets" in contract["stable_public_exports"]
    assert "template_asset" in contract["stable_public_exports"]
    assert "stage_deliverable" in contract["stable_public_exports"]
    assert "bridge_plan" in contract["stable_public_exports"]
    assert "capability_commitment" in contract["stable_public_exports"]
    assert "public_sample_package" in contract["stable_public_exports"]
    assert "hala_stats_acceptance_gate" in contract["stable_public_exports"]
    assert "hala_stats_acceptance_case" in contract["stable_public_exports"]
    assert "hala_stats_bridge_plan" in contract["stable_public_exports"]
    assert "hala_stats_capability_commitment" in contract["stable_public_exports"]
    assert "formal_object" in contract["python_only_public_exports"]
    assert "workflow_contract" in contract["python_only_public_exports"]
    assert "acceptance_gate" in contract["python_only_public_exports"]
    assert "acceptance_case" in contract["python_only_public_exports"]
    assert "workflow_entry_asset_bundle" in contract["python_only_public_exports"]
    assert "write_workflow_entry_assets" in contract["python_only_public_exports"]
    assert "template_asset" in contract["python_only_public_exports"]
    assert "stage_deliverable" in contract["python_only_public_exports"]
    assert "bridge_plan" in contract["python_only_public_exports"]
    assert "capability_commitment" in contract["python_only_public_exports"]
    assert "public_sample_package" in contract["python_only_public_exports"]
    assert "hala_stats_acceptance_gate" in contract["python_only_public_exports"]
    assert "hala_stats_acceptance_case" in contract["python_only_public_exports"]
    assert "hala_stats_bridge_plan" in contract["python_only_public_exports"]
    assert "hala_stats_capability_commitment" in contract["python_only_public_exports"]
    assert "foundation_freeze_ready" in contract["frozen_result_object_exports"]
    assert "formal_objects" in contract["frozen_result_object_exports"]
    assert "formal_object" in contract["frozen_result_object_exports"]
    assert "workflow_contracts" in contract["frozen_result_object_exports"]
    assert "workflow_contract" in contract["frozen_result_object_exports"]
    assert "acceptance_gates" in contract["frozen_result_object_exports"]
    assert "acceptance_gate" in contract["frozen_result_object_exports"]
    assert "acceptance_cases" in contract["frozen_result_object_exports"]
    assert "acceptance_case" in contract["frozen_result_object_exports"]
    assert "acceptance_suite_definition" in contract["frozen_result_object_exports"]
    assert "internal_acceptance_gates" in contract["frozen_result_object_exports"]
    assert "internal_acceptance_cases" in contract["frozen_result_object_exports"]
    assert "internal_acceptance_suite_definition" in contract["frozen_result_object_exports"]
    assert "internal_acceptance_suite" in contract["frozen_result_object_exports"]
    assert "template_assets" in contract["frozen_result_object_exports"]
    assert "template_asset" in contract["frozen_result_object_exports"]
    assert "internal_template_assets" in contract["frozen_result_object_exports"]
    assert "template_payloads" in contract["frozen_result_object_exports"]
    assert "internal_template_payloads" in contract["frozen_result_object_exports"]
    assert "stage_deliverables" in contract["frozen_result_object_exports"]
    assert "stage_deliverable" in contract["frozen_result_object_exports"]
    assert "internal_stage_deliverables" in contract["frozen_result_object_exports"]
    assert "bridge_plans" in contract["frozen_result_object_exports"]
    assert "bridge_plan" in contract["frozen_result_object_exports"]
    assert "capability_commitments" in contract["frozen_result_object_exports"]
    assert "capability_commitment" in contract["frozen_result_object_exports"]
    assert "shared_foundation_reuse_points" in contract["frozen_result_object_exports"]
    assert "foundation_backflow_targets" in contract["frozen_result_object_exports"]
    assert "public_sample_packages" in contract["frozen_result_object_exports"]
    assert "public_sample_package" in contract["frozen_result_object_exports"]
    assert "internal_sample_packages" in contract["frozen_result_object_exports"]
    assert "internal_performance_profiles" in contract["frozen_result_object_exports"]
    assert "internal_foundation_asset_bundle" in contract["frozen_result_object_exports"]
    assert "workflow_entry_asset_bundle" in contract["frozen_result_object_exports"]
    assert "write_workflow_entry_assets" in contract["frozen_result_object_exports"]
    assert "sample_case_assets" in contract["frozen_result_object_exports"]
    assert "internal_sample_case_assets" in contract["frozen_result_object_exports"]
    assert "internal_workspace_entry" in contract["frozen_result_object_exports"]


def test_friendly_workspace_entry_matches_canonical_builder_and_frozen_asset():
    entry = workspace_entry()
    assert entry.to_dict() == hala_stats_workspace_entry(public_only=True).to_dict()
    assert entry.to_dict() == _resource_json("hala-stats/workspace_entry/stats_workspace_entry.json")
    assert entry.to_dict() == foundation_asset_bundle()["workspace_entry/stats_workspace_entry.json"]


def test_internal_workspace_entry_alias_matches_internal_builder_and_inventory():
    entry = internal_workspace_entry()
    assert entry.to_dict() == hala_stats_workspace_entry(public_only=False).to_dict()
    assert entry.to_dict() == workspace_entry(public_only=False).to_dict()
    assert (
        entry.asset_inventory["validation_sample_case:internal_weighted_summary_benchmark_v1"]
        == "rsrc/hala-stats/public_samples/internal_weighted_summary_benchmark_v1.json"
    )
    assert (
        entry.asset_inventory["validation_sample_package:internal_weighted_summary_benchmark_v1"]
        == "rsrc/hala-stats/public_samples/internal_weighted_summary_benchmark_package_v1.json"
    )


def test_friendly_workflow_entry_asset_bundle_matches_canonical_builder():
    case = _resource_json("hala-stats/public_samples/descriptive_teaching_case_v1.json")
    weights = case.get("weights") or None

    assert workflow_entry_asset_bundle(
        case["values"],
        workflow_id="data_ingestion_and_cleaning_normalization",
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
    ) == hala_stats_workflow_entry_asset_bundle(
        case["values"],
        workflow_id="data_ingestion_and_cleaning_normalization",
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
    )


def test_friendly_workflow_entry_writer_matches_canonical_bundle(tmp_path):
    case = _resource_json("hala-stats/public_samples/distribution_family_replication_case_v1.json")
    weights = case.get("weights") or None
    expected_bundle = hala_stats_workflow_entry_asset_bundle(
        case["values"],
        workflow_id="model_selection_and_inference_configuration",
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
    )

    written = write_workflow_entry_assets(
        case["values"],
        output_root=tmp_path,
        workflow_id="model_selection_and_inference_configuration",
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
    )

    assert set(written) == set(expected_bundle)
    assert len(written) == 1
    for relative_path, expected_payload in expected_bundle.items():
        with (tmp_path / relative_path).open("r", encoding="utf-8") as handle:
            assert json.load(handle) == expected_payload


def test_foundation_bundle_freezes_canonical_workflow_entry_assets():
    teaching_case = _resource_json("hala-stats/public_samples/descriptive_teaching_case_v1.json")
    replication_case = _resource_json(
        "hala-stats/public_samples/distribution_family_replication_case_v1.json"
    )
    frozen_bundle = foundation_asset_bundle()
    manifest = foundation_manifest()
    checklist = foundation_stage_checklist()
    resource_root = Path(__file__).resolve().parents[3] / "rsrc" / "hala-stats"

    expected_bundles = (
        hala_stats_workflow_entry_asset_bundle(
            teaching_case["values"],
            workflow_id="statistical_object_modeling_and_experiment_boundary_confirmation",
            weights=teaching_case.get("weights") or None,
            outlier_method=teaching_case.get("outlier_method", "iqr"),
        ),
        hala_stats_workflow_entry_asset_bundle(
            teaching_case["values"],
            workflow_id="data_ingestion_and_cleaning_normalization",
            weights=teaching_case.get("weights") or None,
            outlier_method=teaching_case.get("outlier_method", "iqr"),
        ),
        hala_stats_workflow_entry_asset_bundle(
            replication_case["values"],
            workflow_id="model_selection_and_inference_configuration",
            weights=replication_case.get("weights") or None,
            outlier_method=replication_case.get("outlier_method", "iqr"),
        ),
    )

    for bundle in expected_bundles:
        for relative_path, expected_payload in bundle.items():
            assert frozen_bundle[relative_path] == expected_payload
            assert f"rsrc/hala-stats/{relative_path}" in manifest["asset_paths"]
            with (resource_root / relative_path).open("r", encoding="utf-8") as handle:
                assert json.load(handle) == expected_payload

    assert (
        checklist.public_asset_inventory[
            "workflow_entry:statistical_object_modeling_and_experiment_boundary_confirmation"
        ]
        == "rsrc/hala-stats/workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json"
    )
    assert (
        checklist.public_asset_inventory["workflow_entry:data_ingestion_and_cleaning_normalization"]
        == "rsrc/hala-stats/workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json"
    )
    assert (
        checklist.public_asset_inventory["workflow_entry:model_selection_and_inference_configuration"]
        == "rsrc/hala-stats/workspace_entry/model_selection_and_inference_configuration_workflow_entry.json"
    )


def test_friendly_acceptance_suite_matches_canonical_builder_and_frozen_asset():
    report = acceptance_suite()
    assert report.to_dict() == hala_stats_acceptance_suite(public_only=True).to_dict()
    assert report.to_dict() == _resource_json(
        "hala-stats/acceptance_reports/stats_foundation_freeze_regression.json"
    )
    assert report.to_dict() == foundation_asset_bundle()[
        "acceptance_reports/stats_foundation_freeze_regression.json"
    ]


def test_internal_acceptance_suite_alias_is_live_and_includes_validation_benchmark():
    thresholds = foundation.StatsAcceptanceThresholds()
    report = internal_acceptance_suite(thresholds=thresholds)
    computed = hala_stats_acceptance_suite(
        public_only=False,
        thresholds=thresholds,
    )
    aliased = acceptance_suite(public_only=False, thresholds=thresholds)

    assert report.packet_id == computed.packet_id == aliased.packet_id
    assert report.workflow_stage == computed.workflow_stage == aliased.workflow_stage
    assert report.sample_ids == computed.sample_ids == aliased.sample_ids
    assert report.functionality_score == pytest.approx(computed.functionality_score)
    assert report.functionality_score == pytest.approx(aliased.functionality_score)
    assert report.numerical_stability_drift == pytest.approx(computed.numerical_stability_drift)
    assert report.numerical_stability_drift == pytest.approx(aliased.numerical_stability_drift)
    assert report.functionality_pass is computed.functionality_pass is aliased.functionality_pass
    assert report.numerical_stability_pass is computed.numerical_stability_pass is aliased.numerical_stability_pass
    assert report.performance_pass is computed.performance_pass is aliased.performance_pass
    assert {item.code for item in report.diagnostics} == {
        item.code for item in computed.diagnostics
    }
    assert {item.code for item in report.diagnostics} == {
        item.code for item in aliased.diagnostics
    }
    assert "internal_weighted_summary_benchmark_v1" in report.sample_ids
    diagnostics = {item.code: item for item in report.diagnostics}
    weighted_benchmark = diagnostics["HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_MEASURED"]
    assert weighted_benchmark.context["case_id"] == "internal_weighted_summary_benchmark_v1"
    assert weighted_benchmark.context["sample_count"] == 16
    assert weighted_benchmark.context["weight_count"] == 16
    assert weighted_benchmark.context["outlier_method"] == "zscore"
    assert weighted_benchmark.context["observations_per_second"] > 0.0


def test_internal_validation_sample_assets_are_wired_into_foundation_metadata():
    case = _resource_json("hala-stats/public_samples/internal_weighted_summary_benchmark_v1.json")
    package = _resource_json(
        "hala-stats/public_samples/internal_weighted_summary_benchmark_package_v1.json"
    )
    internal_packages = [item.to_dict() for item in internal_sample_packages()]
    internal_package = next(
        item
        for item in hala_stats_internal_sample_packages()
        if item.sample_id == package["sample_id"]
    )
    checklist = foundation_stage_checklist(public_only=False)
    bundle = internal_foundation_asset_bundle()

    assert any(item.case_id == case["case_id"] and not item.public for item in acceptance_cases(public_only=False))
    assert any(item["sample_id"] == package["sample_id"] for item in internal_packages)
    assert package["sample_id"] in [item.sample_id for item in hala_stats_internal_sample_packages()]
    assert (
        checklist.internal_validation_asset_inventory[
            "validation_sample_case:internal_weighted_summary_benchmark_v1"
        ]
        == "rsrc/hala-stats/public_samples/internal_weighted_summary_benchmark_v1.json"
    )
    assert (
        checklist.internal_validation_asset_inventory[
            "validation_sample_package:internal_weighted_summary_benchmark_v1"
        ]
        == "rsrc/hala-stats/public_samples/internal_weighted_summary_benchmark_package_v1.json"
    )
    assert "public_samples/internal_weighted_summary_benchmark_v1.json" in bundle
    assert "public_samples/internal_weighted_summary_benchmark_package_v1.json" in bundle
    assert bundle["public_samples/internal_weighted_summary_benchmark_v1.json"] == case
    assert bundle["public_samples/internal_weighted_summary_benchmark_package_v1.json"] == package
    assert internal_package.weights == tuple(case["weights"])
    assert internal_package.result_package.summary.weighted is True
    assert internal_package.result_package.summary.weight_sum == pytest.approx(sum(case["weights"]))
    assert internal_package.result_package.cache_package.robust_location == pytest.approx(
        internal_package.result_package.robust_metrics.huber_location
    )
    assert internal_package.result_package.cache_package.robust_scale == pytest.approx(
        internal_package.result_package.robust_metrics.huber_scale
    )
    assert all(
        item.code != "HALA_STATS_WEIGHTED_RESULT_PACKAGE_MIXED_SEMANTICS"
        for item in internal_package.result_package.diagnostics
    )
    assert all(
        item.code != "HALA_STATS_WEIGHTED_CACHE_MIXED_SEMANTICS"
        for item in internal_package.result_package.cache_package.diagnostics
    )
    assert package["weights"] == case["weights"]
    assert package["result_package"]["summary"]["weighted"] is True
    assert package["result_package"]["summary"]["weight_sum"] == pytest.approx(sum(case["weights"]))
    assert package["result_package"]["cache_package"]["robust_location"] == pytest.approx(
        package["result_package"]["robust_metrics"]["huber_location"]
    )
    assert package["result_package"]["cache_package"]["robust_scale"] == pytest.approx(
        package["result_package"]["robust_metrics"]["huber_scale"]
    )


def test_friendly_result_package_writer_matches_the_canonical_bundle(tmp_path):
    case = _resource_json("hala-stats/public_samples/descriptive_teaching_case_v1.json")
    weights = case.get("weights") or None
    expected_bundle = hala_stats_result_object_asset_bundle(
        case["values"],
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
        outlier_threshold=case.get("outlier_threshold"),
    )

    written = write_result_package_assets(
        case["values"],
        output_root=tmp_path,
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
        outlier_threshold=case.get("outlier_threshold"),
    )

    assert set(written) == set(expected_bundle)
    assert len(written) == 7
    for relative_path, expected_payload in expected_bundle.items():
        with (tmp_path / relative_path).open("r", encoding="utf-8") as handle:
            assert json.load(handle) == expected_payload


def test_friendly_internal_foundation_writer_matches_the_canonical_bundle(tmp_path):
    expected_bundle = hala_stats_internal_frozen_asset_bundle()

    written = write_internal_foundation_assets(output_root=tmp_path)

    assert set(written) == set(expected_bundle)
    for relative_path, expected_payload in expected_bundle.items():
        with (tmp_path / relative_path).open("r", encoding="utf-8") as handle:
            assert json.load(handle) == expected_payload


def test_result_package_reuses_summary_robust_and_distribution_builders_for_cache(monkeypatch):
    values = [1.0, 2.0, 2.5, 3.5, 5.0, 8.0]
    weights = [1.0, 1.2, 0.8, 1.5, 1.1, 1.7]
    call_counts = {"summary": 0, "robust": 0, "compare": 0}

    original_summary = foundation.hala_stats_statistical_summary
    original_robust = foundation.hala_stats_robust_metrics_table
    original_compare = foundation.hala_stats_distribution_compare_card

    def wrap_summary(*args, **kwargs):
        call_counts["summary"] += 1
        return original_summary(*args, **kwargs)

    def wrap_robust(*args, **kwargs):
        call_counts["robust"] += 1
        return original_robust(*args, **kwargs)

    def wrap_compare(*args, **kwargs):
        call_counts["compare"] += 1
        return original_compare(*args, **kwargs)

    monkeypatch.setattr(foundation, "hala_stats_statistical_summary", wrap_summary)
    monkeypatch.setattr(foundation, "hala_stats_robust_metrics_table", wrap_robust)
    monkeypatch.setattr(foundation, "hala_stats_distribution_compare_card", wrap_compare)

    package = foundation.hala_stats_result_object_package(
        values,
        weights=weights,
        percentiles=(10.0, 90.0),
        outlier_method="zscore",
    )

    assert call_counts == {"summary": 1, "robust": 1, "compare": 1}
    assert set(package.cache_package.quantiles) == {"25%", "50%", "75%"}
    assert package.cache_package.robust_location == package.robust_metrics.huber_location
    assert package.cache_package.normality_consensus_05 == package.distribution_compare.normality_consensus_05


def test_foundation_bundle_freezes_canonical_formal_object_and_cache_assets():
    case = _resource_json("hala-stats/public_samples/descriptive_teaching_case_v1.json")
    weights = case.get("weights") or None
    expected_bundle = hala_stats_result_object_asset_bundle(
        case["values"],
        weights=weights,
        outlier_method=case.get("outlier_method", "iqr"),
        outlier_threshold=case.get("outlier_threshold"),
    )
    written_assets = result_package_contract()["runtime_asset_export"]["written_assets"]
    manifest = foundation_manifest()
    checklist = foundation_stage_checklist()
    frozen_bundle = foundation_asset_bundle()
    resource_root = Path(__file__).resolve().parents[3] / "rsrc" / "hala-stats"

    for relative_path in written_assets.values():
        assert relative_path in frozen_bundle
        assert frozen_bundle[relative_path] == expected_bundle[relative_path]
        assert f"rsrc/hala-stats/{relative_path}" in manifest["asset_paths"]
        with (resource_root / relative_path).open("r", encoding="utf-8") as handle:
            assert json.load(handle) == expected_bundle[relative_path]

    assert (
        checklist.public_asset_inventory["result_object_asset:summary"]
        == f"rsrc/hala-stats/{written_assets['summary']}"
    )
    assert (
        checklist.public_asset_inventory["result_object_asset:robust_metrics"]
        == f"rsrc/hala-stats/{written_assets['robust_metrics']}"
    )
    assert (
        checklist.public_asset_inventory["result_object_asset:distribution_compare"]
        == f"rsrc/hala-stats/{written_assets['distribution_compare']}"
    )
    assert (
        checklist.public_asset_inventory["result_object_asset:outlier_record"]
        == f"rsrc/hala-stats/{written_assets['outlier_record']}"
    )
    assert (
        checklist.public_asset_inventory["cache_package_asset"]
        == f"rsrc/hala-stats/{written_assets['cache_package']}"
    )
    assert (
        checklist.public_asset_inventory["result_interpretation_asset"]
        == f"rsrc/hala-stats/{written_assets['result_interpretation']}"
    )
    assert expected_bundle[written_assets["result_interpretation"]][
        "packet_id"
    ] == foundation.HALA_STATS_INTERPRETATION_PACKET


def test_public_mad_helpers_align_with_frozen_robust_metrics_table():
    values = [1.0, 2.0, 2.0, 3.0, 100.0]
    robust = foundation.hala_stats_robust_metrics_table(values)

    assert stats.raw_mad(values) == pytest.approx(robust.mad)
    assert stats.normalized_mad(values) == pytest.approx(robust.normalized_mad)
    assert stats.mad(values) == pytest.approx(robust.normalized_mad)
    assert biweight_midvariance(values) == pytest.approx(robust.biweight_midvariance)
    assert qn_scale(values) == pytest.approx(robust.qn_scale)
    assert sn_scale(values) == pytest.approx(robust.sn_scale)


def test_public_summary_helpers_align_with_frozen_statistical_summary_object():
    values = [1.0, 2.0, 4.0, 8.0]
    summary = foundation.hala_stats_statistical_summary(values)

    assert stats.geometric_mean(values) == pytest.approx(summary.geometric_mean)
    assert stats.harmonic_mean(values) == pytest.approx(summary.harmonic_mean)
    assert stats.trimmed_mean(values, 0.05) == pytest.approx(summary.trimmed_mean_05)
    assert winsorized_mean(values, 0.05) == pytest.approx(summary.winsorized_mean_05)


def test_axis_none_scalar_front_door_prefers_foundation_low_level_bridge(monkeypatch):
    calls = []

    def fake_low_level(name, value, *extra_args):
        calls.append((name, extra_args))
        if name == "mean_all":
            return 1.25
        if name == "median":
            return 2.5
        if name == "trimmed_mean":
            return 3.5
        if name == "winsorized_mean":
            return 3.75
        if name == "percentile":
            return extra_args[0] / 10.0
        if name == "geometric_mean":
            return 7.0
        if name == "harmonic_mean":
            return 8.0
        if name == "mad":
            return 4.0
        if name == "biweight_midvariance":
            return 9.0
        if name == "qn_scale":
            return 10.0
        if name == "sn_scale":
            return 11.0
        if name == "skewness":
            return 5.0
        if name == "kurtosis":
            return 6.0
        return None

    monkeypatch.setattr(foundation, "_native_low_level_statistic", fake_low_level)

    assert stats.mean([1.0, 2.0, 3.0]) == 1.25
    assert stats.median([1.0, 2.0, 3.0]) == 2.5
    assert stats.trimmed_mean([1.0, 2.0, 3.0, 4.0], 0.1) == 3.5
    assert winsorized_mean([1.0, 2.0, 3.0, 4.0], 0.05) == 3.75
    assert stats.percentile([1.0, 2.0, 3.0], 25.0) == 2.5
    assert stats.quantile([1.0, 2.0, 3.0], 0.25) == 2.5
    assert stats.geometric_mean([1.0, 2.0, 3.0]) == 7.0
    assert stats.harmonic_mean([1.0, 2.0, 3.0]) == 8.0
    assert stats.raw_mad([1.0, 2.0, 3.0]) == 4.0
    assert stats.mad([1.0, 2.0, 3.0]) == pytest.approx(4.0 * 1.4826)
    assert biweight_midvariance([1.0, 2.0, 3.0]) == 9.0
    assert qn_scale([1.0, 2.0, 3.0]) == 10.0
    assert sn_scale([1.0, 2.0, 3.0]) == 11.0
    assert stats.skewness([1.0, 2.0, 3.0]) == 5.0
    assert stats.kurtosis([1.0, 2.0, 3.0, 4.0]) == 6.0

    call_names = [name for name, _ in calls]
    assert call_names[:5] == [
        "mean_all",
        "median",
        "trimmed_mean",
        "winsorized_mean",
        "percentile",
    ]
    assert "winsorized_mean" in call_names
    assert "geometric_mean" in call_names
    assert "harmonic_mean" in call_names
    assert "mad" in call_names
    assert "biweight_midvariance" in call_names
    assert "qn_scale" in call_names
    assert "sn_scale" in call_names
    assert "skewness" in call_names
    assert "kurtosis" in call_names


def test_statistical_summary_uses_low_level_native_fallback_when_composite_bridge_is_missing(
    monkeypatch,
):
    values = [1.0, 2.0, 3.0, 4.0]
    calls = []
    percentile_values = {
        25.0: 1.75,
        50.0: 2.5,
        75.0: 3.25,
        90.0: 3.7,
    }

    def fake_low_level(name, value, *extra_args):
        calls.append((name, extra_args))
        if name == "mean_all":
            return 2.5
        if name == "median":
            return 2.5
        if name == "percentile":
            return percentile_values[float(extra_args[0])]
        if name == "skewness":
            return 0.0
        if name == "kurtosis":
            return -1.36
        return None

    monkeypatch.setattr(foundation, "_native_stats_statistical_summary", lambda *args, **kwargs: None)
    monkeypatch.setattr(foundation, "_native_low_level_statistic", fake_low_level)

    summary = foundation.hala_stats_statistical_summary(
        values,
        percentiles=(25.0, 50.0, 75.0, 90.0),
    )

    assert summary.weighted is False
    assert summary.mean == pytest.approx(2.5)
    assert summary.median == pytest.approx(2.5)
    assert summary.q1 == pytest.approx(1.75)
    assert summary.q3 == pytest.approx(3.25)
    assert summary.skewness == pytest.approx(0.0)
    assert summary.kurtosis == pytest.approx(-1.36)
    assert summary.percentiles[foundation._label_percentile(25.0)] == pytest.approx(1.75)
    assert summary.percentiles[foundation._label_percentile(50.0)] == pytest.approx(2.5)
    assert summary.percentiles[foundation._label_percentile(75.0)] == pytest.approx(3.25)
    assert summary.percentiles[foundation._label_percentile(90.0)] == pytest.approx(3.7)

    call_names = [name for name, _ in calls]
    assert "mean_all" in call_names
    assert "median" in call_names
    assert "skewness" in call_names
    assert "kurtosis" in call_names
    assert {
        float(args[0])
        for name, args in calls
        if name == "percentile"
    } == {25.0, 50.0, 75.0, 90.0}


def test_weighted_result_package_freezes_pairwise_robust_semantics():
    values = [1.1, 1.3, 1.8, 2.0, 2.2, 2.4, 2.7, 2.9, 3.1, 3.5, 3.8, 4.0, 4.4, 4.8, 5.2, 5.5]
    weights = [1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0, 2.1, 2.2, 2.3, 2.4, 2.5]

    package = foundation.hala_stats_result_object_package(values, weights=weights, outlier_method="zscore")
    public_robust = stats.robust_metrics(values, weights=weights)

    summary_diagnostics = {item.code: item for item in package.summary.diagnostics}
    robust_diagnostics = {item.code: item for item in package.robust_metrics.diagnostics}
    package_diagnostics = {item.code: item for item in package.diagnostics}
    cache_diagnostics = {item.code: item for item in package.cache_package.diagnostics}

    assert package.summary.weighted is True
    assert public_robust == package.robust_metrics
    assert "HALA_STATS_WEIGHTED_SUMMARY_MIXED_SEMANTICS" not in summary_diagnostics
    assert package.distribution_compare.sample_count == len(values)
    assert package.distribution_compare.effective_count == len(values)
    assert package.distribution_compare.normality_consensus_05 is True
    assert package.outlier_record.method == "zscore"
    assert package.outlier_record.outlier_count == 0
    assert package.outlier_record.outlier_fraction == pytest.approx(0.0)
    assert package.summary.geometric_mean == pytest.approx(3.2370551070438864)
    assert package.summary.harmonic_mean == pytest.approx(2.922102012677076)
    assert package.summary.trimmed_mean_05 == pytest.approx(3.534920634920635)
    assert package.summary.winsorized_mean_05 == pytest.approx(3.5156388642413487)
    assert package.summary.mad == pytest.approx(1.1278340080971658)
    assert package.summary.aad == pytest.approx(1.10765306122449)
    assert package.robust_metrics.median == pytest.approx(3.5115384615384615)
    assert package.robust_metrics.mad == pytest.approx(1.1278340080971658)
    assert package.robust_metrics.qn_scale == pytest.approx(2.097025069637883)
    assert package.robust_metrics.sn_scale == pytest.approx(1.5842090796073702)
    assert package.robust_metrics.huber_location == pytest.approx(3.5304652207537313)
    assert package.robust_metrics.huber_scale == pytest.approx(1.0746135907697463)
    assert package.robust_metrics.hodges_lehmann == pytest.approx(3.52743993993994)
    assert package.robust_metrics.tau_scale == pytest.approx(1.2940438384581257)
    assert package.cache_package.robust_location == pytest.approx(package.robust_metrics.huber_location)
    assert package.cache_package.robust_scale == pytest.approx(package.robust_metrics.huber_scale)
    assert package.cache_package.normality_consensus_05 == package.distribution_compare.normality_consensus_05
    assert robust_diagnostics == {}
    assert "HALA_STATS_WEIGHTED_RESULT_PACKAGE_MIXED_SEMANTICS" not in package_diagnostics
    assert "HALA_STATS_WEIGHTED_CACHE_MIXED_SEMANTICS" not in cache_diagnostics
    assert package_diagnostics == {}
    assert cache_diagnostics == {}


def test_weighted_distribution_and_outlier_public_wrappers_match_foundation_builders():
    values = [1.2, 1.4, 1.9, 2.2, 2.8, 3.1, 3.7, 4.6]
    weights = [0.5, 0.8, 1.0, 1.2, 1.6, 1.8, 2.0, 2.4]

    public_compare = stats.distribution_compare(values, weights=weights)
    foundation_compare = foundation.hala_stats_distribution_compare_card(
        values,
        weights=weights,
    )
    assert public_compare.ks_statistic == pytest.approx(foundation_compare.ks_statistic)
    assert public_compare.ks_pvalue == pytest.approx(foundation_compare.ks_pvalue)
    assert public_compare.shapiro_wilk_statistic == pytest.approx(
        foundation_compare.shapiro_wilk_statistic
    )
    assert public_compare.shapiro_wilk_pvalue == pytest.approx(foundation_compare.shapiro_wilk_pvalue)
    assert math.isnan(public_compare.anderson_darling_statistic)
    assert math.isnan(foundation_compare.anderson_darling_statistic)
    assert math.isnan(public_compare.anderson_darling_pvalue)
    assert math.isnan(foundation_compare.anderson_darling_pvalue)
    assert public_compare.jarque_bera_statistic == pytest.approx(foundation_compare.jarque_bera_statistic)
    assert public_compare.jarque_bera_pvalue == pytest.approx(foundation_compare.jarque_bera_pvalue)
    assert public_compare.lilliefors_statistic == pytest.approx(foundation_compare.lilliefors_statistic)
    assert public_compare.lilliefors_pvalue == pytest.approx(foundation_compare.lilliefors_pvalue)
    assert public_compare.normality_consensus_05 == foundation_compare.normality_consensus_05
    assert public_compare.diagnostics == foundation_compare.diagnostics

    assert stats.outlier_record(
        values,
        weights=weights,
        method="modified_zscore",
    ) == foundation.hala_stats_outlier_sample_record(
        values,
        weights=weights,
        method="modified_zscore",
    )


def test_public_contract_advertises_raw_and_normalized_mad_helpers():
    contract = stats._stats_public_contract()

    assert "raw_mad" in contract["stable_public_exports"]
    assert "normalized_mad" in contract["stable_public_exports"]
    assert "raw_mad" in contract["python_only_public_exports"]
    assert "normalized_mad" in contract["python_only_public_exports"]


def test_public_contract_advertises_robust_scalar_helpers():
    contract = stats._stats_public_contract()

    assert "winsorized_mean" in contract["stable_public_exports"]
    assert "biweight_midvariance" in contract["stable_public_exports"]
    assert "qn_scale" in contract["stable_public_exports"]
    assert "sn_scale" in contract["stable_public_exports"]
    assert "winsorized_mean" in contract["python_only_public_exports"]
    assert "biweight_midvariance" in contract["python_only_public_exports"]
    assert "qn_scale" in contract["python_only_public_exports"]
    assert "sn_scale" in contract["python_only_public_exports"]
