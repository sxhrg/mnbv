import json
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest.mock import patch

import hala.control.foundation as foundation_module
import hala.control.formal as formal_module

from hala.control import (
    ClassicControlDiagnosticRoute,
    ClassicControlFormalObjectBundleValidation,
    ClassicControlPublicAcceptanceSurface,
    ClassicControlCapabilityPromotionStatus,
    classic_control_acceptance_case_find,
    classic_control_acceptance_case_report,
    classic_control_acceptance_case_report_format,
    classic_control_acceptance_case_reports,
    classic_control_acceptance_cases,
    classic_control_acceptance_evaluation,
    classic_control_acceptance_evaluation_format,
    classic_control_acceptance_gate_spec_find,
    classic_control_acceptance_gates,
    classic_control_write_acceptance_case_report_document,
    classic_control_write_acceptance_evaluation_document,
    classic_control_delivery_checklist_item_find,
    classic_control_diagnostic_contract,
    classic_control_diagnostic_contract_id,
    classic_control_diagnostic_contract_version,
    classic_control_diagnostic_acceptance_notes,
    classic_control_diagnostic_formal_object_tags,
    classic_control_diagnostic_shared_foundation_tags,
    classic_control_diagnostic_workspace_entry_routes,
    classic_control_diagnostic_workspace_entry_tags,
    classic_control_diagnostic_workspace_route_tags,
    classic_control_diagnostic_whole_machine_entry_targets,
    classic_control_external_bridge_find,
    classic_control_external_bridges,
    classic_control_first_usable_readiness_report,
    classic_control_first_usable_readiness_report_format,
    classic_control_write_first_usable_readiness_report_document,
    classic_control_foundation_freeze_ready,
    classic_control_foundation_backflow_targets,
    classic_control_foundation_asset_document,
    classic_control_foundation_asset_document_read,
    classic_control_foundation_asset_documents,
    classic_control_foundation_asset_status,
    classic_control_foundation_asset_sync_report_format,
    classic_control_foundation_manifest,
    classic_control_foundation_manifest_format,
    classic_control_foundation_packet,
    classic_control_foundation_source_docs,
    classic_control_foundation_writeback_document,
    classic_control_foundation_writeback_documents,
    classic_control_foundation_workspace_entry,
    classic_control_foundation_workspace_entry_format,
    classic_control_frozen_asset_descriptor_find,
    classic_control_frozen_objects,
    classic_control_hardware_evaluation_lanes,
    classic_control_integration_targets,
    classic_control_performance_measurement_policy,
    classic_control_performance_profile,
    classic_control_performance_profile_id,
    classic_control_performance_baseline_cases,
    classic_control_performance_baseline_case,
    classic_control_relationship_contract_find,
    classic_control_relationship_contracts,
    classic_control_promotion_rule_find,
    classic_control_capability_promotion_statuses,
    classic_control_public_acceptance_surface_find,
    classic_control_public_acceptance_surfaces,
    classic_control_public_capabilities,
    classic_control_foundation_freeze_gate_report,
    classic_control_foundation_freeze_gate_report_format,
    classic_control_load_frozen_sample_package,
    classic_control_public_sample_package,
    classic_control_public_sample_package_find,
    classic_control_reference_profiles,
    classic_control_reference_alignment,
    classic_control_shared_foundation_reuse_points,
    classic_control_surface_packet,
    classic_control_stage_deliverable,
    classic_control_stage_deliverable_find,
    classic_control_workspace_entry_asset_path,
    classic_control_workspace_entry_routes,
    classic_control_workspace_route_contract_find,
    classic_control_workspace_route_contracts,
    classic_control_template_asset,
    classic_control_template_asset_find,
    classic_control_user_role_profile_find,
    classic_control_verify_foundation_assets,
    classic_control_write_foundation_asset_sync_report_document,
    classic_control_write_foundation_asset_document,
    classic_control_write_foundation_freeze_gate_report_document,
    classic_control_write_foundation_manifest_document,
    classic_control_write_foundation_writeback_document,
    classic_control_write_foundation_writeback_documents,
    classic_control_write_foundation_workspace_entry_document,
    classic_control_write_foundation_assets,
    evaluate_formal_object_bundle,
    freeze_explanation_report,
    hala_control_classic_evaluate_formal_object_bundle,
    hala_control_classic_validate_formal_object_bundle,
    hala_control_classic_acceptance_case_find,
    hala_control_classic_acceptance_case_report_format,
    hala_control_classic_acceptance_case_reports,
    hala_control_classic_acceptance_evaluation_format,
    hala_control_classic_acceptance_gate_spec_find,
    hala_control_classic_write_acceptance_case_report_document,
    hala_control_classic_write_acceptance_evaluation_document,
    hala_control_classic_delivery_checklist_item_find,
    hala_control_classic_diagnostic_contract_id,
    hala_control_classic_diagnostic_contract_version,
    hala_control_classic_diagnostic_acceptance_notes,
    hala_control_classic_diagnostic_formal_object_tags,
    hala_control_classic_diagnostic_shared_foundation_tags,
    hala_control_classic_diagnostic_workspace_entry_routes,
    hala_control_classic_diagnostic_workspace_entry_tags,
    hala_control_classic_diagnostic_workspace_route_tags,
    hala_control_classic_diagnostic_whole_machine_entry_targets,
    hala_control_classic_external_bridge_find,
    hala_control_classic_first_usable_readiness_report,
    hala_control_classic_first_usable_readiness_report_format,
    hala_control_classic_write_first_usable_readiness_report_document,
    hala_control_classic_foundation_backflow_targets,
    hala_control_classic_foundation_asset_document,
    hala_control_classic_foundation_asset_document_read,
    hala_control_classic_foundation_asset_documents,
    hala_control_classic_foundation_asset_status,
    hala_control_classic_foundation_asset_sync_report_format,
    hala_control_classic_foundation_source_docs,
    hala_control_classic_foundation_writeback_document,
    hala_control_classic_foundation_writeback_documents,
    hala_control_classic_foundation_workspace_entry,
    hala_control_classic_foundation_manifest_format,
    hala_control_classic_frozen_objects,
    hala_control_classic_hardware_evaluation_lanes,
    hala_control_classic_integration_targets,
    hala_control_classic_make_foundation_case_package,
    hala_control_classic_performance_baseline_case,
    hala_control_classic_performance_measurement_policy,
    hala_control_classic_performance_profile_id,
    hala_control_classic_relationship_contract_find,
    hala_control_classic_promotion_rule_find,
    hala_control_classic_capability_promotion_statuses,
    hala_control_classic_public_acceptance_surface_find,
    hala_control_classic_public_acceptance_surfaces,
    hala_control_classic_foundation_freeze_gate_report,
    hala_control_classic_foundation_freeze_gate_report_format,
    hala_control_classic_public_sample_package,
    hala_control_classic_public_sample_package_find,
    hala_control_classic_reference_alignment,
    hala_control_classic_surface_packet,
    hala_control_classic_stage_deliverable,
    hala_control_classic_stage_deliverable_find,
    hala_control_classic_template_asset,
    hala_control_classic_template_asset_find,
    hala_control_classic_user_role_profile_find,
    hala_control_classic_verify_foundation_assets,
    hala_control_classic_write_foundation_asset_sync_report_document,
    hala_control_classic_write_foundation_asset_document,
    hala_control_classic_write_foundation_freeze_gate_report_document,
    hala_control_classic_write_foundation_manifest_document,
    hala_control_classic_write_foundation_writeback_document,
    hala_control_classic_write_foundation_writeback_documents,
    hala_control_classic_write_workspace_entry_document,
    hala_control_classic_workspace_entry_format,
    hala_control_classic_workspace_entry_asset_path,
    hala_control_classic_workspace_route_contracts,
    make_foundation_case_package,
    make_frequency_research_package,
    make_result_object_foundation_package,
    make_teaching_example_package,
    make_tuning_cache_foundation_package,
    validate_formal_object_bundle,
)


def _formal_object_bundle_fixture(
    *,
    acceptance_summary: bool,
):
    package = make_result_object_foundation_package()
    report = package.explanation_report
    if not acceptance_summary:
        report = freeze_explanation_report(
            package.control_object,
            package.stability_margin_archive,
            package.frequency_response_record,
            metadata=package.explanation_report.metadata,
        )
    return (
        package.control_object,
        package.frequency_response_record,
        package.stability_margin_archive,
        report,
    )


class ClassicControlFoundationContractTests(unittest.TestCase):
    def test_formal_object_bundle_validation_reports_freeze_ready_objects(
        self,
    ) -> None:
        control_object, freq_record, archive, report = _formal_object_bundle_fixture(
            acceptance_summary=True
        )

        validation = evaluate_formal_object_bundle(
            control_object,
            freq_record,
            archive,
            report,
            require_acceptance_summary=True,
        )

        self.assertTrue(validation.passed)
        self.assertEqual(validation.failing_checks, ())
        self.assertIsInstance(
            validation,
            ClassicControlFormalObjectBundleValidation,
        )
        self.assertEqual(
            validation.control_object_id,
            control_object.identity.object_id,
        )
        self.assertEqual(
            validation.object_ids["frequency_response_record"],
            freq_record.identity.object_id,
        )
        self.assertEqual(
            validation.shared_foundation_keys,
            tuple(sorted(control_object.shared_foundation)),
        )
        self.assertTrue(validation.check_results["metadata_stage_alignment"])
        self.assertTrue(validation.check_results["report_acceptance_summary"])
        self.assertEqual(
            hala_control_classic_evaluate_formal_object_bundle(
                control_object,
                freq_record,
                archive,
                report,
                require_acceptance_summary=True,
            ),
            validation,
        )
        self.assertEqual(
            hala_control_classic_validate_formal_object_bundle(
                control_object,
                freq_record,
                archive,
                report,
                require_acceptance_summary=True,
            ),
            validation,
        )

    def test_formal_object_bundle_validation_requires_acceptance_summary_when_requested(
        self,
    ) -> None:
        control_object, freq_record, archive, report = _formal_object_bundle_fixture(
            acceptance_summary=False
        )

        validation = evaluate_formal_object_bundle(
            control_object,
            freq_record,
            archive,
            report,
            require_acceptance_summary=True,
        )

        self.assertFalse(validation.passed)
        self.assertIn("report_acceptance_summary", validation.failing_checks)
        self.assertFalse(validation.check_results["report_acceptance_summary"])
        permissive_validation = validate_formal_object_bundle(
            control_object,
            freq_record,
            archive,
            report,
            require_acceptance_summary=False,
        )
        self.assertTrue(permissive_validation.passed)
        with self.assertRaisesRegex(
            ValueError,
            "report_acceptance_summary",
        ):
            validate_formal_object_bundle(
                control_object,
                freq_record,
                archive,
                report,
                require_acceptance_summary=True,
            )

    def test_acceptance_gate_spec_find_returns_internal_gate_not_present_in_public_only_view(self) -> None:
        gate = classic_control_acceptance_gate_spec_find("classic_control_package_path_gate")
        public_gate_ids = {
            item.gate_id
            for item in classic_control_acceptance_gates(public_only=True)
        }

        self.assertIsNotNone(gate)
        assert gate is not None
        self.assertEqual(gate.metric_id, "package_kind_coverage_ratio")
        self.assertNotIn(gate.gate_id, public_gate_ids)
        self.assertEqual(
            hala_control_classic_acceptance_gate_spec_find(gate.gate_id),
            gate,
        )

    def test_acceptance_case_find_returns_public_result_object_case(self) -> None:
        case = classic_control_acceptance_case_find("classic_control_result_object_case_v1")
        public_case_ids = {
            item.case_id
            for item in classic_control_acceptance_cases(public_only=True)
        }

        self.assertIsNotNone(case)
        assert case is not None
        self.assertTrue(case.public)
        self.assertEqual(case.package_kind, "control_identification_result_object_package")
        self.assertIn(case.case_id, public_case_ids)
        self.assertEqual(
            hala_control_classic_acceptance_case_find(case.case_id),
            case,
        )

    def test_acceptance_case_reports_respect_public_only_filter_and_alias(self) -> None:
        all_reports = classic_control_acceptance_case_reports(public_only=False)
        public_reports = classic_control_acceptance_case_reports(public_only=True)
        all_case_ids = {report.case.case_id for report in all_reports}
        public_case_ids = {report.case.case_id for report in public_reports}

        self.assertIn("classic_control_result_object_case_v1", all_case_ids)
        self.assertIn("classic_control_result_object_case_v1", public_case_ids)
        self.assertEqual(len(all_reports), len(public_reports))
        alias_reports = hala_control_classic_acceptance_case_reports(public_only=True)
        self.assertEqual(
            tuple(report.case.case_id for report in alias_reports),
            tuple(report.case.case_id for report in public_reports),
        )
        self.assertEqual(
            tuple(report.passed for report in alias_reports),
            tuple(report.passed for report in public_reports),
        )

    def test_public_acceptance_surfaces_are_exported_and_route_aligned(self) -> None:
        surfaces = classic_control_public_acceptance_surfaces()
        route_contracts = classic_control_workspace_route_contracts()
        public_report_ids = tuple(
            report.case.case_id
            for report in classic_control_acceptance_case_reports(public_only=True)
        )
        workspace_entry = classic_control_foundation_workspace_entry()

        self.assertEqual(
            tuple(surface.case_id for surface in surfaces),
            public_report_ids,
        )

        surface = classic_control_public_acceptance_surface_find(
            "classic_control_result_object_case_v1"
        )
        self.assertIsNotNone(surface)
        assert surface is not None
        self.assertIsInstance(surface, ClassicControlPublicAcceptanceSurface)
        self.assertTrue(surface.passed)
        self.assertEqual(surface.failing_gate_ids, ())
        self.assertEqual(
            surface.package_kind,
            "control_identification_result_object_package",
        )
        self.assertEqual(surface.workspace_entry_id, workspace_entry.entry_id)
        self.assertEqual(surface.route_count, len(surface.route_ids))
        self.assertEqual(
            set(surface.route_ids),
            {
                route.route_id
                for route in route_contracts
                if surface.package_kind in route.package_kinds
                and route.target in surface.route_targets
            },
        )
        self.assertEqual(
            set(surface.route_targets),
            {
                route.target
                for route in route_contracts
                if route.route_id in surface.route_ids
            },
        )
        self.assertEqual(
            hala_control_classic_public_acceptance_surfaces(),
            surfaces,
        )
        self.assertEqual(
            hala_control_classic_public_acceptance_surface_find(surface.case_id),
            surface,
        )

    def test_acceptance_case_report_format_matches_internal_case_contract(self) -> None:
        report = classic_control_acceptance_case_report(
            "classic_control_result_object_case_v1"
        )
        formatted = classic_control_acceptance_case_report_format(report)

        self.assertIn(
            "AcceptanceCase: classic_control_result_object_case_v1",
            formatted,
        )
        self.assertIn(
            "PackageKind: control_identification_result_object_package",
            formatted,
        )
        self.assertIn("Public: yes", formatted)
        self.assertIn("Passed: yes", formatted)
        self.assertIn("FailingGates: 0", formatted)
        self.assertEqual(
            hala_control_classic_acceptance_case_report_format(report),
            formatted,
        )

    def test_acceptance_evaluation_format_reports_public_only_success(self) -> None:
        evaluation = classic_control_acceptance_evaluation(public_only=True)
        formatted = classic_control_acceptance_evaluation_format(
            evaluation,
            public_only=True,
        )

        self.assertIn("PublicOnly: yes", formatted)
        self.assertIn("CaseReports: 4", formatted)
        self.assertIn("Passed: yes", formatted)
        self.assertIn("FailingGates: 0", formatted)
        self.assertEqual(
            hala_control_classic_acceptance_evaluation_format(
                evaluation,
                public_only=True,
            ),
            formatted,
        )

    def test_acceptance_and_asset_sync_document_writers_materialize_text_outputs(
        self,
    ) -> None:
        report = classic_control_acceptance_case_report(
            "classic_control_result_object_case_v1"
        )
        evaluation = classic_control_acceptance_evaluation(public_only=True)
        sync_report = classic_control_verify_foundation_assets()

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            case_output = root_path / "docs" / "acceptance_case.txt"
            evaluation_output = root_path / "docs" / "acceptance_evaluation.txt"
            sync_output = root_path / "docs" / "foundation_asset_sync.txt"
            alias_case_output = root_path / "alias" / "acceptance_case.txt"
            alias_evaluation_output = root_path / "alias" / "acceptance_evaluation.txt"
            alias_sync_output = root_path / "alias" / "foundation_asset_sync.txt"

            written_case = classic_control_write_acceptance_case_report_document(
                case_output,
                report,
            )
            written_evaluation = classic_control_write_acceptance_evaluation_document(
                evaluation_output,
                evaluation,
                public_only=True,
            )
            written_sync = classic_control_write_foundation_asset_sync_report_document(
                sync_output,
                sync_report,
            )
            alias_case = hala_control_classic_write_acceptance_case_report_document(
                alias_case_output,
                report,
            )
            alias_evaluation = hala_control_classic_write_acceptance_evaluation_document(
                alias_evaluation_output,
                evaluation,
                public_only=True,
            )
            alias_sync = hala_control_classic_write_foundation_asset_sync_report_document(
                alias_sync_output,
                sync_report,
            )

            self.assertEqual(
                written_case.read_text(encoding="utf-8"),
                classic_control_acceptance_case_report_format(report),
            )
            self.assertEqual(
                written_evaluation.read_text(encoding="utf-8"),
                classic_control_acceptance_evaluation_format(
                    evaluation,
                    public_only=True,
                ),
            )
            self.assertEqual(
                written_sync.read_text(encoding="utf-8"),
                classic_control_foundation_asset_sync_report_format(sync_report),
            )
            self.assertEqual(
                alias_case.read_text(encoding="utf-8"),
                hala_control_classic_acceptance_case_report_format(report),
            )
            self.assertEqual(
                alias_evaluation.read_text(encoding="utf-8"),
                hala_control_classic_acceptance_evaluation_format(
                    evaluation,
                    public_only=True,
                ),
            )
            self.assertEqual(
                alias_sync.read_text(encoding="utf-8"),
                hala_control_classic_foundation_asset_sync_report_format(sync_report),
            )

    def test_workspace_route_contracts_alias_existing_entry_routes(self) -> None:
        route_contracts = classic_control_workspace_route_contracts()
        entry_routes = classic_control_workspace_entry_routes()

        self.assertEqual(route_contracts, entry_routes)
        self.assertEqual(
            hala_control_classic_workspace_route_contracts(),
            route_contracts,
        )

        first_route = route_contracts[0]
        self.assertEqual(
            classic_control_workspace_route_contract_find(first_route.route_id),
            first_route,
        )

    def test_relationship_contract_find_is_exported_with_alias_parity(self) -> None:
        relationship = classic_control_relationship_contracts()[0]

        self.assertEqual(
            classic_control_relationship_contract_find(relationship.relationship_id),
            relationship,
        )
        self.assertEqual(
            hala_control_classic_relationship_contract_find(
                relationship.relationship_id
            ),
            relationship,
        )
        self.assertIsNone(
            classic_control_relationship_contract_find(
                "classic_control_missing_relationship"
            )
        )

    def test_direct_diagnostic_and_performance_metadata_helpers_match_frozen_contracts(self) -> None:
        diagnostic_contract = classic_control_diagnostic_contract()
        performance_profile = classic_control_performance_profile()

        self.assertEqual(
            classic_control_diagnostic_contract_id(),
            diagnostic_contract.contract_id,
        )
        self.assertEqual(
            classic_control_diagnostic_contract_version(),
            diagnostic_contract.version,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_contract_id(),
            diagnostic_contract.contract_id,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_contract_version(),
            diagnostic_contract.version,
        )
        self.assertEqual(
            classic_control_performance_profile_id(),
            performance_profile.profile_id,
        )
        self.assertEqual(
            classic_control_performance_measurement_policy(),
            performance_profile.measurement_policy,
        )
        self.assertEqual(
            hala_control_classic_performance_profile_id(),
            performance_profile.profile_id,
        )
        self.assertEqual(
            hala_control_classic_performance_measurement_policy(),
            performance_profile.measurement_policy,
        )

    def test_direct_diagnostic_tag_and_route_helpers_match_frozen_contract(self) -> None:
        diagnostic_contract = classic_control_diagnostic_contract()
        workspace_routes = classic_control_diagnostic_workspace_entry_routes()

        self.assertEqual(
            classic_control_diagnostic_shared_foundation_tags(),
            diagnostic_contract.shared_foundation_tags,
        )
        self.assertEqual(
            classic_control_diagnostic_shared_foundation_tags(),
            (
                "runtime_error_model_aligned",
                "diagnostic_labels_aligned",
                "allocator_object_pool_aligned",
                "array_container_reuse_target",
                "numeric_core_reuse_target",
            ),
        )
        self.assertEqual(
            classic_control_diagnostic_workspace_entry_tags(),
            diagnostic_contract.workspace_entry_tags,
        )
        self.assertEqual(
            classic_control_diagnostic_workspace_entry_tags(),
            (
                "workspace_entry_ready",
                "scheduler_entry_ready",
                "project_entry_ready",
            ),
        )
        self.assertEqual(
            classic_control_diagnostic_workspace_route_tags(),
            diagnostic_contract.workspace_route_tags,
        )
        self.assertEqual(
            classic_control_diagnostic_workspace_route_tags(),
            (
                "desktop_workspace_route_ready",
                "task_scheduler_route_ready",
                "project_space_route_ready",
                "frozen_package_route_bound",
            ),
        )
        self.assertEqual(
            workspace_routes,
            diagnostic_contract.workspace_entry_routes,
        )
        self.assertEqual(
            workspace_routes,
            (
                ClassicControlDiagnosticRoute(
                    route_id="control.classic.desktop_workspace_entry",
                    target="desktop_workspace",
                ),
                ClassicControlDiagnosticRoute(
                    route_id="control.classic.task_scheduler_entry",
                    target="task_scheduler",
                ),
                ClassicControlDiagnosticRoute(
                    route_id="control.classic.project_space_entry",
                    target="project_space",
                ),
            ),
        )
        self.assertEqual(
            hala_control_classic_diagnostic_shared_foundation_tags(),
            diagnostic_contract.shared_foundation_tags,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_workspace_entry_tags(),
            diagnostic_contract.workspace_entry_tags,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_workspace_route_tags(),
            diagnostic_contract.workspace_route_tags,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_workspace_entry_routes(),
            diagnostic_contract.workspace_entry_routes,
        )

    def test_top_level_diagnostic_formal_object_and_entry_target_helpers_are_exported(self) -> None:
        diagnostic_contract = classic_control_diagnostic_contract()

        self.assertEqual(
            classic_control_diagnostic_acceptance_notes(),
            diagnostic_contract.acceptance_notes,
        )
        self.assertEqual(
            classic_control_diagnostic_formal_object_tags(),
            diagnostic_contract.formal_object_tags,
        )
        self.assertEqual(
            classic_control_diagnostic_whole_machine_entry_targets(),
            diagnostic_contract.whole_machine_entry_targets,
        )
        self.assertEqual(
            set(classic_control_diagnostic_formal_object_tags()),
            {
                "control_object",
                "stability_margin_archive",
                "frequency_response_record",
                "explanation_report",
            },
        )
        self.assertEqual(
            set(classic_control_diagnostic_acceptance_notes()),
            {
                "frequency_grid_below_minimum_points",
                "phase_margin_below_target",
                "gain_margin_below_target",
                "formal_object_linkage_incomplete",
                "numeric_stability_gate_failed",
                "build_time_exceeds_budget",
            },
        )
        self.assertEqual(
            classic_control_diagnostic_whole_machine_entry_targets(),
            ("desktop_workspace", "task_scheduler", "project_space"),
        )
        self.assertEqual(
            hala_control_classic_diagnostic_acceptance_notes(),
            diagnostic_contract.acceptance_notes,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_formal_object_tags(),
            diagnostic_contract.formal_object_tags,
        )
        self.assertEqual(
            hala_control_classic_diagnostic_whole_machine_entry_targets(),
            diagnostic_contract.whole_machine_entry_targets,
        )

    def test_foundation_metadata_helpers_match_frozen_packet(self) -> None:
        foundation_packet = classic_control_foundation_packet()
        reference_alignment = classic_control_reference_alignment()

        self.assertEqual(
            classic_control_frozen_objects(),
            foundation_packet.frozen_objects,
        )
        self.assertEqual(
            hala_control_classic_frozen_objects(),
            foundation_packet.frozen_objects,
        )
        self.assertEqual(
            classic_control_integration_targets(),
            foundation_packet.integration_targets,
        )
        self.assertEqual(
            hala_control_classic_integration_targets(),
            foundation_packet.integration_targets,
        )
        self.assertEqual(
            classic_control_workspace_entry_asset_path(),
            foundation_packet.workspace_entry_asset_path,
        )
        self.assertEqual(
            hala_control_classic_workspace_entry_asset_path(),
            foundation_packet.workspace_entry_asset_path,
        )
        self.assertEqual(
            reference_alignment,
            foundation_packet.reference_alignment,
        )
        self.assertIsNot(reference_alignment, foundation_packet.reference_alignment)
        self.assertEqual(
            hala_control_classic_reference_alignment(),
            foundation_packet.reference_alignment,
        )
        self.assertEqual(
            classic_control_hardware_evaluation_lanes(),
            foundation_packet.hardware_evaluation_lanes,
        )
        self.assertEqual(
            hala_control_classic_hardware_evaluation_lanes(),
            foundation_packet.hardware_evaluation_lanes,
        )

    def test_external_bridge_find_is_exported_with_frozen_exit_contract(self) -> None:
        bridge = classic_control_external_bridge_find(
            "legacy_mat_csv_format_bridge"
        )

        self.assertIsNotNone(bridge)
        assert bridge is not None
        self.assertIn("historical teaching", bridge.scope)
        self.assertIn("foundation_freeze", bridge.scope)
        self.assertIn(
            "control_identification_result_object_package",
            bridge.replacement_plan,
        )
        self.assertIn("ad-hoc bridge scripts", bridge.exit_condition)
        self.assertEqual(
            hala_control_classic_external_bridge_find(bridge.bridge_id),
            bridge,
        )

    def test_template_asset_find_matches_frozen_template_contract(self) -> None:
        template = classic_control_template_asset_find(
            "classic_control_teaching_template"
        )

        self.assertIsNotNone(template)
        assert template is not None
        self.assertEqual(
            template.reference_profile,
            "matlab_control_system_toolbox_workflow_reference",
        )
        self.assertEqual(template.builder, "make_teaching_example_package")
        self.assertEqual(
            hala_control_classic_template_asset_find(template.template_id),
            template,
        )

    def test_direct_metadata_accessors_match_frozen_lookup_helpers(self) -> None:
        template = classic_control_template_asset("classic_control_teaching_template")
        self.assertIsNotNone(template)
        assert template is not None
        self.assertEqual(
            template,
            classic_control_template_asset_find(template.template_id),
        )
        self.assertEqual(
            hala_control_classic_template_asset(template.template_id),
            template,
        )
        self.assertIsNone(classic_control_template_asset("missing_template"))

        public_sample = classic_control_public_sample_package(
            "classic_control_teaching_case_v1"
        )
        self.assertIsNotNone(public_sample)
        assert public_sample is not None
        self.assertEqual(
            public_sample,
            classic_control_public_sample_package_find(public_sample.sample_id),
        )
        self.assertEqual(
            hala_control_classic_public_sample_package(public_sample.sample_id),
            public_sample,
        )
        result_sample = classic_control_public_sample_package(
            "classic_control_result_object_case_v1"
        )
        self.assertIsNotNone(result_sample)
        assert result_sample is not None
        self.assertEqual(
            result_sample.package_kind,
            "control_identification_result_object_package",
        )

        baseline_case = classic_control_performance_baseline_case(public_sample.sample_id)
        self.assertIsNotNone(baseline_case)
        assert baseline_case is not None
        self.assertEqual(baseline_case.case_id, public_sample.sample_id)
        self.assertEqual(
            hala_control_classic_performance_baseline_case(baseline_case.case_id),
            baseline_case,
        )
        self.assertIsNone(classic_control_performance_baseline_case("missing_case"))

        deliverable = classic_control_stage_deliverable("foundation_workspace_entry")
        self.assertIsNotNone(deliverable)
        assert deliverable is not None
        self.assertEqual(
            deliverable,
            classic_control_stage_deliverable_find(deliverable.deliverable_id),
        )
        self.assertEqual(
            hala_control_classic_stage_deliverable(deliverable.deliverable_id),
            deliverable,
        )
        self.assertIsNone(classic_control_stage_deliverable("missing_deliverable"))

    def test_stage_deliverable_find_matches_frozen_foundation_delivery(self) -> None:
        deliverable = classic_control_stage_deliverable_find(
            "foundation_workspace_entry"
        )

        self.assertIsNotNone(deliverable)
        assert deliverable is not None
        self.assertEqual(
            deliverable.asset_path,
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
        )
        self.assertEqual(deliverable.category, "integration")
        self.assertEqual(
            hala_control_classic_stage_deliverable_find(deliverable.deliverable_id),
            deliverable,
        )
        self.assertIsNone(
            classic_control_stage_deliverable_find("missing_foundation_delivery")
        )

    def test_governance_finders_are_exported_through_top_level_surface(self) -> None:
        checklist_item = classic_control_delivery_checklist_item_find(
            "foundation_integration_delivery"
        )
        role = classic_control_user_role_profile_find(
            "control_system_application_researcher"
        )
        promotion = classic_control_promotion_rule_find(
            "control_identification_result_object_package"
        )

        self.assertIsNotNone(checklist_item)
        assert checklist_item is not None
        self.assertEqual(checklist_item.category, "integration")
        self.assertEqual(
            hala_control_classic_delivery_checklist_item_find(
                checklist_item.delivery_id
            ),
            checklist_item,
        )

        self.assertIsNotNone(role)
        assert role is not None
        self.assertIn("controller_selection_tuning_config", role.served_workflows)
        self.assertEqual(
            hala_control_classic_user_role_profile_find(role.role_id),
            role,
        )

        self.assertIsNotNone(promotion)
        assert promotion is not None
        self.assertEqual(promotion.target_stage, "first_usable_capability")
        self.assertEqual(
            hala_control_classic_promotion_rule_find(promotion.capability_id),
            promotion,
        )

    def test_capability_promotion_statuses_explain_stage_advancement_boundary(
        self,
    ) -> None:
        first_usable_statuses = classic_control_capability_promotion_statuses(
            "first_usable_capability"
        )
        all_statuses = classic_control_capability_promotion_statuses()

        self.assertEqual(len(first_usable_statuses), 2)
        self.assertTrue(
            all(
                isinstance(status, ClassicControlCapabilityPromotionStatus)
                for status in all_statuses
            )
        )
        result_status = next(
            status
            for status in first_usable_statuses
            if status.capability_id == "control_identification_result_object_package"
        )
        tuning_status = next(
            status
            for status in first_usable_statuses
            if status.capability_id == "tuning_closed_loop_cache_package"
        )
        hardware_status = next(
            status
            for status in all_statuses
            if status.capability_id == "cuda_identification_scan_lane"
        )

        self.assertFalse(result_status.ready)
        self.assertEqual(result_status.status, "blocked")
        self.assertEqual(result_status.blocking_reasons, ("blocking_bridges",))
        self.assertIn(
            "matlab_workflow_reference_bridge",
            result_status.blocking_bridge_ids,
        )
        self.assertEqual(tuning_status.target_commitment.value, "mainline_ready")
        self.assertIn("closed-loop cache", tuning_status.condition)
        self.assertEqual(
            hardware_status.status,
            "deferred_to_performance_closure",
        )
        self.assertEqual(
            hardware_status.blocking_reasons,
            ("target_stage_deferred",),
        )
        self.assertEqual(
            hala_control_classic_capability_promotion_statuses(
                "first_usable_capability"
            ),
            first_usable_statuses,
        )

    def test_public_sample_package_find_resolves_public_sample_and_internal_opt_in(self) -> None:
        public_sample = classic_control_public_sample_package_find(
            "classic_control_teaching_case_v1"
        )

        self.assertIsNotNone(public_sample)
        assert public_sample is not None
        self.assertEqual(
            public_sample.template_id,
            "classic_control_teaching_template",
        )
        self.assertEqual(
            public_sample.package_kind,
            "bench_regression_sample_package",
        )
        self.assertEqual(
            hala_control_classic_public_sample_package_find(public_sample.sample_id),
            public_sample,
        )
        result_sample = classic_control_public_sample_package_find(
            "classic_control_result_object_case_v1"
        )
        self.assertIsNotNone(result_sample)
        assert result_sample is not None
        self.assertEqual(
            result_sample.package_kind,
            "control_identification_result_object_package",
        )

    def test_public_sample_package_freezes_asset_provenance_when_frozen_asset_exists(
        self,
    ) -> None:
        public_sample = classic_control_public_sample_package_find(
            "classic_control_teaching_case_v1"
        )

        self.assertIsNotNone(public_sample)
        assert public_sample is not None
        self.assertEqual(public_sample.asset_source, "frozen_asset")
        self.assertTrue(public_sample.frozen_asset_present)
        self.assertTrue(public_sample.uses_frozen_asset)
        self.assertEqual(
            public_sample.resolved_asset_path,
            str(foundation_module._resolve_asset_path(public_sample.asset_path)),
        )
        self.assertEqual(
            public_sample.frozen_package_id,
            public_sample.package.package_id,
        )
        self.assertIn(
            "HALA_CONTROL_PUBLIC_SAMPLE_FROZEN_ASSET",
            {diagnostic.code for diagnostic in public_sample.diagnostics},
        )

    def test_public_sample_package_builder_fallback_keeps_declared_asset_path(
        self,
    ) -> None:
        missing_path: Path | None = None
        original_resolve_asset_path = foundation_module._resolve_asset_path

        def _missing_sample_resolve(path: str) -> Path:
            normalized = str(path).replace("\\", "/")
            if normalized.endswith("classic_control_teaching_case_package.json"):
                assert missing_path is not None
                return missing_path
            return original_resolve_asset_path(path)

        with tempfile.TemporaryDirectory() as tmpdir:
            missing_path = Path(tmpdir) / "classic_control_teaching_case_package.json"
            foundation_module._cached_public_sample_packages.cache_clear()
            try:
                with patch(
                    "hala.control.foundation._resolve_asset_path",
                    side_effect=_missing_sample_resolve,
                ):
                    public_sample = classic_control_public_sample_package_find(
                        "classic_control_teaching_case_v1"
                    )
            finally:
                foundation_module._cached_public_sample_packages.cache_clear()

        self.assertIsNotNone(public_sample)
        assert public_sample is not None
        self.assertEqual(
            public_sample.asset_path,
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
        )
        self.assertEqual(public_sample.resolved_asset_path, str(missing_path))
        self.assertEqual(public_sample.asset_source, "builder_fallback")
        self.assertFalse(public_sample.frozen_asset_present)
        self.assertFalse(public_sample.uses_frozen_asset)
        self.assertIsNone(public_sample.frozen_package_id)
        self.assertIn(
            "HALA_CONTROL_PUBLIC_SAMPLE_ASSET_MISSING",
            {diagnostic.code for diagnostic in public_sample.diagnostics},
        )

    def test_frozen_sample_loader_returns_isolated_cached_packages(self) -> None:
        first = classic_control_load_frozen_sample_package(
            "classic_control_teaching_case_v1"
        )
        second = classic_control_load_frozen_sample_package(
            "classic_control_teaching_case_v1"
        )

        self.assertEqual(first.package_id, second.package_id)
        self.assertIsNot(first, second)
        self.assertIsNot(first.control_object, second.control_object)

        first.control_object.metadata["mutated"] = True
        first.explanation_report.interpretation_notes.append("mutated")

        self.assertNotIn("mutated", second.control_object.metadata)
        self.assertNotIn("mutated", second.explanation_report.interpretation_notes)

    def test_acceptance_case_report_returns_isolated_cached_package_graph(self) -> None:
        first = classic_control_acceptance_case_report(
            "classic_control_teaching_case_v1"
        )
        second = classic_control_acceptance_case_report(
            "classic_control_teaching_case_v1"
        )

        self.assertEqual(first.metrics, second.metrics)
        self.assertTrue(first.passed)
        self.assertIsNot(first, second)
        self.assertIsNot(first.result_package, second.result_package)

        first.result_package.control_object.metadata["mutated"] = True
        first.result_package.explanation_report.interpretation_notes.append("mutated")

        self.assertNotIn("mutated", second.result_package.control_object.metadata)
        self.assertNotIn(
            "mutated",
            second.result_package.explanation_report.interpretation_notes,
        )

    def test_foundation_case_package_builder_dispatch_matches_frozen_case_builders(self) -> None:
        expected_packages = {
            "classic_control_teaching_case_v1": make_teaching_example_package,
            "classic_control_frequency_research_case_v1": make_frequency_research_package,
            "classic_control_result_object_case_v1": make_result_object_foundation_package,
            "classic_control_tuning_cache_case_v1": make_tuning_cache_foundation_package,
        }

        for case_id, builder in expected_packages.items():
            dispatched = make_foundation_case_package(case_id)
            direct = builder()

            self.assertEqual(dispatched.package_id, direct.package_id)
            self.assertEqual(dispatched.package_kind, direct.package_kind)
            self.assertEqual(
                dispatched.metadata.get("formal_stage"),
                "foundation_freeze",
            )
            self.assertEqual(
                hala_control_classic_make_foundation_case_package(case_id).package_id,
                direct.package_id,
            )

    def test_foundation_case_package_builder_rejects_unknown_case(self) -> None:
        with self.assertRaises(ValueError):
            make_foundation_case_package("classic_control_unknown_case")

    def test_foundation_workspace_entry_ready_requires_route_integrity(self) -> None:
        entry = classic_control_foundation_workspace_entry()
        workspace_record = entry.to_workspace_record()

        self.assertTrue(entry.ready)
        self.assertEqual(workspace_record["status"], "ready")
        self.assertEqual(workspace_record["route_count"], 3)
        self.assertEqual(workspace_record["public_sample_count"], 4)
        self.assertEqual(
            workspace_record["supported_package_kinds"],
            [
                "bench_regression_sample_package",
                "control_identification_result_object_package",
                "tuning_closed_loop_cache_package",
            ],
        )
        self.assertEqual(
            hala_control_classic_foundation_workspace_entry().to_workspace_record(),
            workspace_record,
        )

        broken_route = replace(entry.route_contracts[0], target="broken_workspace_target")
        broken_entry = replace(
            entry,
            route_contracts=(broken_route,) + entry.route_contracts[1:],
        )
        self.assertFalse(broken_entry.ready)

    def test_foundation_freeze_ready_requires_workspace_route_alignment(self) -> None:
        route_contracts = classic_control_workspace_entry_routes()
        broken_route = replace(route_contracts[0], package_kinds=())

        self.assertTrue(classic_control_foundation_freeze_ready())
        with patch(
            "hala.control.foundation.classic_control_workspace_entry_routes",
            return_value=(broken_route,) + route_contracts[1:],
        ):
            self.assertFalse(classic_control_foundation_freeze_ready())

    def test_foundation_freeze_gate_report_tracks_checks_and_alias_parity(self) -> None:
        report = classic_control_foundation_freeze_gate_report()

        self.assertTrue(report.ready)
        self.assertEqual(report.status, "ready")
        self.assertEqual(report.failed_check_ids, ())
        self.assertGreater(report.check_count, 0)
        self.assertEqual(report.passed_check_count, report.check_count)
        self.assertAlmostEqual(report.metrics["package_kind_coverage_ratio"], 1.0)
        self.assertIn(
            "shared_foundation_writeback_documents",
            report.check_results,
        )
        self.assertTrue(
            report.check_results["shared_foundation_writeback_documents"]
        )
        self.assertEqual(report.metrics["writeback_document_count"], 5.0)
        self.assertEqual(
            hala_control_classic_foundation_freeze_gate_report(),
            report,
        )

        route_contracts = classic_control_workspace_entry_routes()
        broken_route = replace(route_contracts[0], package_kinds=())
        with patch(
            "hala.control.foundation.classic_control_workspace_entry_routes",
            return_value=(broken_route,) + route_contracts[1:],
        ):
            blocked = classic_control_foundation_freeze_gate_report()
            self.assertFalse(blocked.ready)
            self.assertIn("workspace_routes", blocked.failed_check_ids)

    def test_foundation_freeze_gate_report_format_and_writer_materialize_text_output(
        self,
    ) -> None:
        report = classic_control_foundation_freeze_gate_report()
        formatted = classic_control_foundation_freeze_gate_report_format(report)

        self.assertIn("Status: ready", formatted)
        self.assertIn("FailedChecks: 0", formatted)
        self.assertIn("Check[0]: acceptance_evaluation passed=yes", formatted)
        self.assertEqual(
            hala_control_classic_foundation_freeze_gate_report_format(report),
            formatted,
        )

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            output = root_path / "docs" / "foundation_freeze_gate.txt"
            alias_output = root_path / "alias" / "foundation_freeze_gate.txt"

            written = classic_control_write_foundation_freeze_gate_report_document(
                output,
                report,
            )
            alias_written = (
                hala_control_classic_write_foundation_freeze_gate_report_document(
                    alias_output,
                    report,
                )
            )

            self.assertEqual(written.read_text(encoding="utf-8"), formatted)
            self.assertEqual(alias_written.read_text(encoding="utf-8"), formatted)

    def test_surface_packet_and_source_docs_are_frozen(self) -> None:
        surface_packet = classic_control_surface_packet()
        source_docs = classic_control_foundation_source_docs()
        manifest = classic_control_foundation_manifest()
        manifest_surface_packet = manifest["surface_packet"]
        manifest_source_docs = manifest["source_docs"]
        expected_surface_operations = {
            "classic_control_acceptance_gates",
            "classic_control_acceptance_cases",
            "classic_control_capability_commitment_find",
            "classic_control_relationship_contract_find",
            "classic_control_diagnostic_shared_foundation_tags",
            "classic_control_diagnostic_workspace_entry_tags",
            "classic_control_diagnostic_workspace_route_tags",
            "classic_control_diagnostic_workspace_entry_routes",
            "classic_control_foundation_asset_names",
            "classic_control_asset_paths",
            "classic_control_frozen_asset_descriptors",
            "classic_control_frozen_asset_descriptor_find",
            "classic_control_frozen_asset_text",
            "classic_control_foundation_freeze_gate_report",
            "classic_control_foundation_freeze_gate_report_format",
            "classic_control_write_foundation_freeze_gate_report_document",
            "classic_control_foundation_asset_documents",
            "classic_control_foundation_asset_document",
            "classic_control_foundation_asset_document_read",
            "classic_control_foundation_asset_status",
            "classic_control_formal_asset_packs",
            "classic_control_formal_objects",
            "classic_control_workflow_contracts",
            "classic_control_foundation_source_docs",
            "classic_control_foundation_writeback_documents",
            "classic_control_foundation_writeback_document",
            "classic_control_template_assets",
            "classic_control_template_asset",
            "classic_control_public_sample_packages",
            "classic_control_public_sample_package",
            "classic_control_load_frozen_sample_package",
            "classic_control_promotion_rules",
            "classic_control_stage_deliverables",
            "classic_control_stage_deliverable",
            "classic_control_performance_baseline_case",
            "classic_control_verify_foundation_assets",
            "classic_control_write_foundation_asset_document",
            "classic_control_write_foundation_writeback_document",
            "classic_control_write_foundation_writeback_documents",
            "classic_control_stage_deliverable_find",
            "classic_control_write_foundation_assets",
        }

        self.assertEqual(surface_packet.topic, "control.classic")
        self.assertEqual(surface_packet.surface, "classic_control")
        self.assertEqual(surface_packet.fallback_backend, "python")
        self.assertIn("freeze_control_object", surface_packet.operations)
        self.assertIn(
            "classic_control_foundation_manifest",
            surface_packet.operations,
        )
        self.assertIn(
            "classic_control_surface_packet",
            surface_packet.operations,
        )
        self.assertTrue(
            expected_surface_operations.issubset(set(surface_packet.operations))
        )
        self.assertEqual(
            len(surface_packet.operations),
            len(set(surface_packet.operations)),
        )
        self.assertEqual(
            hala_control_classic_surface_packet().to_dict(),
            surface_packet.to_dict(),
        )

        self.assertEqual(
            source_docs["python_surface"],
            ("src/hala/control/foundation.py", "src/hala/control/__init__.py"),
        )
        self.assertEqual(
            source_docs["native_surface"],
            (
                "csrc/legacy/control/hala_control_classic_freeze.h",
                "csrc/legacy/control/hala_control_classic_freeze.c",
            ),
        )
        self.assertEqual(
            source_docs["rust_surface"],
            ("rsrc/hala-control/src/lib.rs",),
        )
        self.assertEqual(
            source_docs["python_validation_surface"],
            ("src/hala/control/test_foundation_contracts.py",),
        )
        self.assertEqual(
            source_docs["native_validation_surface"],
            ("csrc/legacy/control/test_hala_control_classic_freeze.c",),
        )
        self.assertEqual(
            source_docs["rust_validation_surface"],
            ("rsrc/hala-control/src/lib.rs",),
        )
        self.assertIn(
            "src/hala/control/test_foundation_contracts.py",
            source_docs["validation_surface"],
        )
        self.assertIn(
            "csrc/legacy/control/test_hala_control_classic_freeze.c",
            source_docs["validation_surface"],
        )
        self.assertIn(
            "rsrc/hala-control/src/lib.rs",
            source_docs["validation_surface"],
        )
        self.assertEqual(
            hala_control_classic_foundation_source_docs(),
            source_docs,
        )

        self.assertEqual(
            manifest_surface_packet["topic"],
            surface_packet.topic,
        )
        self.assertEqual(
            manifest_surface_packet["surface"],
            surface_packet.surface,
        )
        self.assertEqual(
            manifest_surface_packet["operations"],
            list(surface_packet.operations),
        )
        self.assertEqual(
            manifest_source_docs["python_validation_surface"],
            ["src/hala/control/test_foundation_contracts.py"],
        )
        self.assertEqual(
            manifest_source_docs["native_validation_surface"],
            ["csrc/legacy/control/test_hala_control_classic_freeze.c"],
        )
        self.assertEqual(
            manifest_source_docs["rust_validation_surface"],
            ["rsrc/hala-control/src/lib.rs"],
        )

    def test_shared_foundation_writeback_documents_are_generated_and_aliasable(self) -> None:
        documents = classic_control_foundation_writeback_documents()
        reuse_points = classic_control_shared_foundation_reuse_points()
        targets = classic_control_foundation_backflow_targets()

        self.assertEqual(tuple(documents), targets)
        self.assertEqual(
            tuple(point.writeback_target for point in reuse_points),
            targets,
        )
        self.assertEqual(
            hala_control_classic_foundation_writeback_documents(),
            documents,
        )
        self.assertEqual(
            hala_control_classic_foundation_backflow_targets(),
            targets,
        )

        first_point = reuse_points[0]
        first_target = first_point.writeback_target
        first_document = classic_control_foundation_writeback_document(first_target)

        self.assertIsNotNone(first_document)
        assert first_document is not None
        self.assertEqual(
            first_document,
            documents[first_target],
        )
        self.assertEqual(
            classic_control_foundation_writeback_document(Path(first_target).name),
            first_document,
        )
        self.assertEqual(
            hala_control_classic_foundation_writeback_document(first_target),
            first_document,
        )
        self.assertIn(f"WritebackTarget: {first_target}", first_document)
        self.assertIn(f"ReuseId: {first_point.reuse_id}", first_document)
        self.assertIn(
            f"FoundationOwner: {first_point.foundation_owner}",
            first_document,
        )
        self.assertIn(
            f"FoundationAsset: {first_point.foundation_asset}",
            first_document,
        )
        self.assertIn(
            f"Commitment: {first_point.commitment.value}",
            first_document,
        )
        self.assertIn("AlignmentNote:", first_document)
        self.assertIsNone(classic_control_foundation_writeback_document("missing_target"))

    def test_shared_foundation_writeback_document_writers_materialize_selected_root(
        self,
    ) -> None:
        documents = classic_control_foundation_writeback_documents()
        first_target = classic_control_foundation_backflow_targets()[0]

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            written = classic_control_write_foundation_writeback_document(
                Path(first_target).name,
                root=root_path,
            )
            alias_written = hala_control_classic_write_foundation_writeback_document(
                first_target,
                root=root_path,
            )
            batch_written = hala_control_classic_write_foundation_writeback_documents(
                root=root_path
            )

            self.assertEqual(written, root_path / Path(first_target))
            self.assertEqual(alias_written, root_path / Path(first_target))
            self.assertEqual(
                written.read_text(encoding="utf-8"),
                documents[first_target],
            )
            self.assertEqual(
                sorted(path.as_posix() for path in batch_written),
                sorted(
                    str((root_path / Path(target)).as_posix())
                    for target in documents
                ),
            )
            self.assertEqual(
                batch_written[0].read_text(encoding="utf-8"),
                documents[first_target],
            )

            with self.assertRaises(KeyError):
                classic_control_write_foundation_writeback_document(
                    "missing_target",
                    root=root_path,
                )

    def test_foundation_asset_document_helpers_expose_frozen_json_assets(self) -> None:
        asset_paths = set(classic_control_foundation_packet().asset_paths)
        documents = classic_control_foundation_asset_documents()
        foundation_path = classic_control_foundation_packet().foundation_packet_asset_path
        workspace_path = classic_control_foundation_workspace_entry().asset_path
        foundation_descriptor = classic_control_frozen_asset_descriptor_find(
            "foundation_packet"
        )
        workspace_descriptor = classic_control_frozen_asset_descriptor_find(
            "workspace_entry"
        )

        self.assertEqual(set(documents), asset_paths)
        self.assertEqual(
            hala_control_classic_foundation_asset_documents(),
            documents,
        )
        self.assertIsNotNone(foundation_descriptor)
        self.assertIsNotNone(workspace_descriptor)
        assert foundation_descriptor is not None
        assert workspace_descriptor is not None
        self.assertEqual(foundation_descriptor.file_asset, foundation_path)
        self.assertEqual(workspace_descriptor.file_asset, workspace_path)

        foundation_document = classic_control_foundation_asset_document(foundation_path)
        workspace_document = classic_control_foundation_asset_document(workspace_path)

        self.assertIsNotNone(foundation_document)
        self.assertIsNotNone(workspace_document)
        assert foundation_document is not None
        assert workspace_document is not None
        self.assertEqual(
            foundation_document["packet"],
            classic_control_foundation_packet().packet,
        )
        self.assertEqual(
            workspace_document["entry_id"],
            classic_control_foundation_workspace_entry().entry_id,
        )
        self.assertTrue(workspace_document["acceptance_evaluation"]["passed"])
        self.assertEqual(
            workspace_document["acceptance_evaluation"]["case_report_count"],
            4,
        )
        expected_build_times = {
            case.case_id: case.build_time_ms
            for case in classic_control_performance_baseline_cases()
        }
        self.assertAlmostEqual(
            workspace_document["acceptance_evaluation"]["metrics"][
                "maximum_build_time_ms"
            ],
            max(expected_build_times.values()),
        )
        self.assertEqual(
            workspace_document["public_acceptance_surface_count"],
            len(classic_control_public_acceptance_surfaces()),
        )
        self.assertEqual(
            tuple(
                surface["case_id"]
                for surface in workspace_document["public_acceptance_surfaces"]
            ),
            tuple(
                surface.case_id
                for surface in classic_control_public_acceptance_surfaces()
            ),
        )
        for surface in workspace_document["public_acceptance_surfaces"]:
            self.assertAlmostEqual(
                surface["metrics"]["build_time_ms"],
                expected_build_times[surface["case_id"]],
            )
        self.assertEqual(
            hala_control_classic_foundation_asset_document(foundation_path),
            foundation_document,
        )
        self.assertEqual(
            hala_control_classic_foundation_asset_document(workspace_path),
            workspace_document,
        )
        self.assertEqual(
            classic_control_foundation_asset_document(foundation_descriptor.asset_id),
            foundation_document,
        )
        self.assertEqual(
            classic_control_foundation_asset_document(Path(workspace_path).name),
            workspace_document,
        )
        self.assertEqual(
            classic_control_foundation_asset_document_read(foundation_path),
            Path(foundation_path).read_text(encoding="utf-8"),
        )
        self.assertEqual(
            hala_control_classic_foundation_asset_document_read(workspace_path),
            Path(workspace_path).read_text(encoding="utf-8"),
        )
        self.assertEqual(
            classic_control_foundation_asset_document_read(
                foundation_descriptor.asset_id
            ),
            Path(foundation_path).read_text(encoding="utf-8"),
        )
        self.assertEqual(
            hala_control_classic_foundation_asset_document_read(
                Path(workspace_path).name
            ),
            Path(workspace_path).read_text(encoding="utf-8"),
        )
        self.assertIsNone(classic_control_foundation_asset_document("missing_asset"))
        with self.assertRaises(KeyError):
            classic_control_foundation_asset_document_read("missing_asset")

    def test_foundation_asset_lookup_prefers_canonical_rsrc_then_falls_back_to_python_mirror(self) -> None:
        foundation_module._foundation_asset.cache_clear()
        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            mirror_dir = root_path / "src" / "hala" / "control" / "assets"
            canonical_dir = root_path / "rsrc" / "hala-control" / "assets"
            mirror_dir.mkdir(parents=True)
            canonical_dir.mkdir(parents=True)

            mirror_path = mirror_dir / "classic_control_foundation_freeze.json"
            canonical_path = canonical_dir / "classic_control_foundation_freeze.json"
            mirror_payload = {"packet": "mirror"}
            canonical_payload = {"packet": "canonical"}

            mirror_path.write_text(json.dumps(mirror_payload), encoding="utf-8")
            canonical_path.write_text(json.dumps(canonical_payload), encoding="utf-8")

            with patch.object(
                foundation_module,
                "_control_asset_dirs",
                return_value=(mirror_dir, canonical_dir),
            ):
                self.assertEqual(
                    foundation_module._foundation_asset_path(),
                    canonical_path,
                )
                self.assertEqual(
                    foundation_module._foundation_asset(),
                    canonical_payload,
                )

                canonical_path.unlink()
                foundation_module._foundation_asset.cache_clear()

                self.assertEqual(
                    foundation_module._foundation_asset_path(),
                    mirror_path,
                )
                self.assertEqual(
                    foundation_module._foundation_asset(),
                    mirror_payload,
                )
        foundation_module._foundation_asset.cache_clear()

    def test_formal_asset_loader_prefers_canonical_rsrc_then_falls_back_to_python_mirror(self) -> None:
        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            mirror_dir = root_path / "src" / "hala" / "control" / "assets"
            canonical_dir = root_path / "rsrc" / "hala-control" / "assets"
            mirror_dir.mkdir(parents=True)
            canonical_dir.mkdir(parents=True)

            mirror_path = mirror_dir / "classic_control_default_acceptance.json"
            canonical_path = canonical_dir / "classic_control_default_acceptance.json"
            mirror_payload = {"profile_name": "mirror"}
            canonical_payload = {"profile_name": "canonical"}

            mirror_path.write_text(json.dumps(mirror_payload), encoding="utf-8")
            canonical_path.write_text(json.dumps(canonical_payload), encoding="utf-8")

            with patch.object(
                formal_module,
                "_asset_dirs",
                return_value=[mirror_dir, canonical_dir],
            ):
                self.assertEqual(
                    formal_module._load_asset_json(
                        "classic_control_default_acceptance"
                    ),
                    canonical_payload,
                )

                canonical_path.unlink()

                self.assertEqual(
                    formal_module._load_asset_json(
                        "classic_control_default_acceptance"
                    ),
                    mirror_payload,
                )

    def test_foundation_asset_sync_helpers_track_frozen_json_assets(self) -> None:
        foundation_path = classic_control_foundation_packet().foundation_packet_asset_path
        workspace_path = classic_control_foundation_workspace_entry().asset_path
        foundation_descriptor = classic_control_frozen_asset_descriptor_find(
            "foundation_packet"
        )
        workspace_descriptor = classic_control_frozen_asset_descriptor_find(
            "workspace_entry"
        )
        sync_report = classic_control_verify_foundation_assets()

        self.assertTrue(sync_report.in_sync)
        self.assertEqual(
            sync_report.checked_assets,
            len(classic_control_foundation_asset_documents()),
        )
        self.assertFalse(sync_report.missing_assets)
        self.assertFalse(sync_report.drifted_assets)
        self.assertEqual(
            hala_control_classic_verify_foundation_assets().to_dict(),
            sync_report.to_dict(),
        )
        self.assertIsNotNone(foundation_descriptor)
        self.assertIsNotNone(workspace_descriptor)
        assert foundation_descriptor is not None
        assert workspace_descriptor is not None

        foundation_status = classic_control_foundation_asset_status(foundation_path)
        workspace_status = classic_control_foundation_asset_status(workspace_path)
        foundation_status_by_id = classic_control_foundation_asset_status(
            foundation_descriptor.asset_id
        )
        workspace_status_by_name = classic_control_foundation_asset_status(
            Path(workspace_path).name
        )
        self.assertIsNotNone(foundation_status)
        self.assertIsNotNone(workspace_status)
        self.assertIsNotNone(foundation_status_by_id)
        self.assertIsNotNone(workspace_status_by_name)
        assert foundation_status is not None
        assert workspace_status is not None
        assert foundation_status_by_id is not None
        assert workspace_status_by_name is not None
        self.assertTrue(foundation_status.exists)
        self.assertTrue(workspace_status.exists)
        self.assertTrue(foundation_status.in_sync)
        self.assertTrue(workspace_status.in_sync)
        self.assertEqual(foundation_status_by_id, foundation_status)
        self.assertEqual(workspace_status_by_name, workspace_status)
        self.assertIn(foundation_status, sync_report.asset_statuses)
        self.assertIn(workspace_status, sync_report.asset_statuses)
        self.assertEqual(
            hala_control_classic_foundation_asset_status(foundation_path),
            foundation_status,
        )
        self.assertEqual(
            json.loads(classic_control_foundation_asset_document_read(foundation_path)),
            classic_control_foundation_asset_document(foundation_path),
        )
        self.assertEqual(
            json.loads(classic_control_foundation_asset_document_read(workspace_path)),
            classic_control_foundation_asset_document(workspace_path),
        )
        self.assertIsNone(classic_control_foundation_asset_status("missing_asset"))

    def test_foundation_asset_write_helpers_materialize_selected_root(self) -> None:
        documents = classic_control_foundation_asset_documents()
        foundation_path = classic_control_foundation_packet().foundation_packet_asset_path
        workspace_path = classic_control_foundation_workspace_entry().asset_path
        foundation_descriptor = classic_control_frozen_asset_descriptor_find(
            "foundation_packet"
        )
        workspace_descriptor = classic_control_frozen_asset_descriptor_find(
            "workspace_entry"
        )
        self.assertIsNotNone(foundation_descriptor)
        self.assertIsNotNone(workspace_descriptor)
        assert foundation_descriptor is not None
        assert workspace_descriptor is not None

        with tempfile.TemporaryDirectory() as root:
            foundation_written = classic_control_write_foundation_asset_document(
                foundation_descriptor.asset_id,
                root=root,
            )
            workspace_written = hala_control_classic_write_foundation_asset_document(
                Path(workspace_descriptor.file_asset).name,
                root=root,
            )

            self.assertEqual(
                json.loads(foundation_written.read_text(encoding="utf-8")),
                documents[foundation_path],
            )
            self.assertEqual(
                json.loads(workspace_written.read_text(encoding="utf-8")),
                documents[workspace_path],
            )

            written = classic_control_write_foundation_assets(root=root)
            self.assertEqual(len(written), len(documents))
            self.assertEqual(
                sorted(path.as_posix() for path in written),
                sorted(
                    str((Path(root) / "rsrc" / "hala-control" / Path(path).relative_to("rsrc/hala-control")).as_posix())
                    for path in documents
                ),
            )

            foundation_status = classic_control_foundation_asset_status(
                foundation_descriptor.asset_id,
                root=root,
            )
            workspace_status = classic_control_foundation_asset_status(
                Path(workspace_descriptor.file_asset).name,
                root=root,
            )
            self.assertIsNotNone(foundation_status)
            self.assertIsNotNone(workspace_status)
            assert foundation_status is not None
            assert workspace_status is not None
            self.assertTrue(foundation_status.exists)
            self.assertTrue(workspace_status.exists)
            self.assertTrue(foundation_status.in_sync)
            self.assertTrue(workspace_status.in_sync)

            foundation_written.write_text(
                json.dumps(documents[foundation_path], ensure_ascii=True, indent=4)
                + "\n",
                encoding="utf-8",
            )
            reformatted_status = classic_control_foundation_asset_status(
                foundation_descriptor.asset_id,
                root=root,
            )
            self.assertIsNotNone(reformatted_status)
            assert reformatted_status is not None
            self.assertTrue(reformatted_status.exists)
            self.assertTrue(reformatted_status.in_sync)
            self.assertEqual(reformatted_status.drift_fields, ())

            self.assertTrue(classic_control_verify_foundation_assets(root=root).in_sync)

            with self.assertRaises(KeyError):
                classic_control_write_foundation_asset_document("missing_asset", root=root)

    def test_foundation_document_formatters_summarize_workspace_manifest_and_readiness(self) -> None:
        workspace_entry = classic_control_foundation_workspace_entry()
        manifest = classic_control_foundation_manifest()
        report = classic_control_first_usable_readiness_report()

        workspace_text = classic_control_foundation_workspace_entry_format(
            workspace_entry
        )
        manifest_text = classic_control_foundation_manifest_format(manifest)
        readiness_text = classic_control_first_usable_readiness_report_format(report)

        self.assertIn(
            "EntryId: workspace_entry.classic_control_foundation",
            workspace_text,
        )
        self.assertIn("RouteCount: 3", workspace_text)
        self.assertIn("PublicSamples: 4", workspace_text)
        self.assertIn(
            "Route[0]: control.classic.desktop_workspace_entry",
            workspace_text,
        )
        self.assertIn("PacketId: P15-CLASSIC-CONTROL-FOUNDATION-001", manifest_text)
        self.assertIn("FoundationReady: yes", manifest_text)
        self.assertIn("FoundationFreezeGateStatus: ready", manifest_text)
        self.assertIn("WritebackDocuments: 5", manifest_text)
        self.assertIn("WorkspaceEntryStatus: ready", manifest_text)
        self.assertIn("FirstUsableStatus: blocked", manifest_text)
        self.assertIn("Status: blocked", readiness_text)
        self.assertEqual(
            hala_control_classic_workspace_entry_format(workspace_entry),
            workspace_text,
        )
        self.assertEqual(
            hala_control_classic_foundation_manifest_format(manifest),
            manifest_text,
        )
        self.assertEqual(
            hala_control_classic_first_usable_readiness_report_format(report),
            readiness_text,
        )

    def test_foundation_document_writers_materialize_text_outputs(self) -> None:
        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            workspace_output = root_path / "docs" / "classic_control_workspace_entry.txt"
            manifest_output = root_path / "docs" / "classic_control_foundation_manifest.txt"
            readiness_output = root_path / "docs" / "classic_control_first_usable_readiness.txt"
            alias_workspace_output = root_path / "alias" / "workspace.txt"
            alias_manifest_output = root_path / "alias" / "manifest.txt"

            written_workspace = classic_control_write_foundation_workspace_entry_document(
                workspace_output
            )
            written_manifest = classic_control_write_foundation_manifest_document(
                manifest_output
            )
            written_readiness = (
                hala_control_classic_write_first_usable_readiness_report_document(
                    readiness_output
                )
            )
            alias_workspace = hala_control_classic_write_workspace_entry_document(
                alias_workspace_output
            )
            alias_manifest = hala_control_classic_write_foundation_manifest_document(
                alias_manifest_output
            )

            self.assertEqual(
                written_workspace.read_text(encoding="utf-8"),
                classic_control_foundation_workspace_entry_format(),
            )
            self.assertEqual(
                written_manifest.read_text(encoding="utf-8"),
                classic_control_foundation_manifest_format(),
            )
            self.assertEqual(
                written_readiness.read_text(encoding="utf-8"),
                classic_control_first_usable_readiness_report_format(),
            )
            self.assertEqual(
                alias_workspace.read_text(encoding="utf-8"),
                classic_control_foundation_workspace_entry_format(),
            )
            self.assertEqual(
                alias_manifest.read_text(encoding="utf-8"),
                classic_control_foundation_manifest_format(),
            )

    def test_foundation_manifest_and_first_usable_report_are_quantified(self) -> None:
        manifest = classic_control_foundation_manifest()
        workspace_entry = manifest["workspace_entry"]
        report = classic_control_first_usable_readiness_report()
        formatted = classic_control_first_usable_readiness_report_format(report)

        self.assertTrue(manifest["foundation_ready"])
        self.assertEqual(
            manifest["foundation_freeze_gate_report"]["status"],
            "ready",
        )
        self.assertEqual(
            manifest["foundation_freeze_gate_report"]["failed_check_count"],
            0,
        )
        self.assertEqual(
            manifest["workspace_entry_id"],
            "workspace_entry.classic_control_foundation",
        )
        self.assertEqual(
            manifest["workspace_entry_asset_path"],
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
        )
        self.assertEqual(manifest["workspace_entry_routes"], manifest["route_contracts"])
        self.assertEqual(
            len(manifest["writeback_documents"]),
            len(classic_control_foundation_backflow_targets()),
        )
        self.assertEqual(
            [item["writeback_target"] for item in manifest["writeback_documents"]],
            list(classic_control_foundation_backflow_targets()),
        )
        self.assertTrue(workspace_entry["ready"])
        self.assertEqual(workspace_entry["status"], "ready")
        self.assertEqual(workspace_entry["route_count"], 3)
        self.assertEqual(workspace_entry["public_sample_count"], 4)
        self.assertEqual(
            manifest["first_usable_readiness_report"],
            report.to_dict(),
        )

        self.assertEqual(report.packet_id, classic_control_foundation_packet().packet)
        self.assertEqual(report.current_stage.value, "foundation_freeze")
        self.assertEqual(report.target_stage.value, "first_usable_capability")
        self.assertIn("tuning-cache", report.target_stage_focus)
        self.assertEqual(report.status, "blocked")
        self.assertTrue(report.foundation_ready)
        self.assertTrue(report.acceptance_all_passed)
        self.assertAlmostEqual(report.workflow_coverage_ratio, 1.0)
        self.assertAlmostEqual(report.package_kind_coverage_ratio, 1.0)
        self.assertAlmostEqual(report.frozen_asset_ready_ratio, 1.0)
        self.assertAlmostEqual(report.public_case_pass_ratio, 1.0)
        self.assertEqual(
            report.public_capability_count,
            len(classic_control_public_capabilities()),
        )
        self.assertEqual(
            report.external_bridge_count,
            len(classic_control_external_bridges()),
        )
        self.assertEqual(
            report.reference_profile_count,
            len(classic_control_reference_profiles()),
        )
        self.assertEqual(
            report.pending_promotion_capability_ids,
            (
                "control_identification_result_object_package",
                "tuning_closed_loop_cache_package",
            ),
        )
        self.assertEqual(
            report.blocking_bridge_ids,
            (
                "matlab_workflow_reference_bridge",
                "legacy_mat_csv_format_bridge",
            ),
        )
        self.assertEqual(report.missing_delivery_categories, ())
        self.assertEqual(report.blocking_reasons, ("blocking_bridges",))
        self.assertIn("Status: blocked", formatted)
        self.assertIn("PendingPromotions: 2", formatted)
        self.assertIn(
            "BlockingBridge[0]: matlab_workflow_reference_bridge",
            formatted,
        )
        self.assertIn("BlockingReason[0]: blocking_bridges", formatted)
        self.assertEqual(
            hala_control_classic_first_usable_readiness_report(),
            report,
        )
        self.assertEqual(
            hala_control_classic_first_usable_readiness_report_format(report),
            formatted,
        )


if __name__ == "__main__":
    unittest.main()
