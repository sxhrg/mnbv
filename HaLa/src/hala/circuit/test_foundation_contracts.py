import json
import tempfile
import unittest
from pathlib import Path

from hala.circuit import (
    HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
    HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
    hala_circuit_acceptance_case,
    hala_circuit_acceptance_case_report,
    hala_circuit_acceptance_case_reports,
    hala_circuit_acceptance_evaluation,
    hala_circuit_acceptance_evaluation_diagnostic,
    hala_circuit_acceptance_evaluation_diagnostics,
    hala_circuit_acceptance_evaluation_format,
    hala_circuit_acceptance_evaluation_format_json,
    hala_circuit_acceptance_gate,
    CIRCUIT_FOUNDATION_FREEZE_MANIFEST,
    HalaCircuitCommitmentLevel,
    HalaCircuitStage,
    hala_circuit_capability_commitment,
    hala_circuit_capability_commitments,
    hala_circuit_acceptance_metric,
    hala_circuit_external_bridge,
    hala_circuit_external_reference_exit_bridge,
    hala_circuit_external_reference_exit_bridges,
    hala_circuit_external_reference_exit_diagnostic,
    hala_circuit_external_reference_exit_diagnostics,
    hala_circuit_external_reference_exit_plan,
    hala_circuit_external_reference_exit_plan_id,
    hala_circuit_external_reference_exit_stage,
    hala_circuit_external_reference_exit_topic,
    hala_circuit_foundation_asset_document,
    hala_circuit_foundation_asset_document_read,
    hala_circuit_foundation_asset_documents,
    hala_circuit_foundation_asset_status,
    hala_circuit_foundation_asset_sync_report_format,
    hala_circuit_foundation_asset_sync_report_format_json,
    hala_circuit_foundation_diagnostic,
    hala_circuit_foundation_manifest,
    hala_circuit_foundation_diagnostics,
    hala_circuit_foundation_freeze_gate,
    hala_circuit_foundation_freeze_gate_diagnostic,
    hala_circuit_foundation_freeze_gate_diagnostics,
    hala_circuit_foundation_packet,
    hala_circuit_formal_asset_pack,
    hala_circuit_formal_object,
    hala_circuit_hardware_promotion_baseline,
    hala_circuit_hardware_promotion_diagnostic,
    hala_circuit_hardware_promotion_diagnostics,
    hala_circuit_hardware_promotion_evidence_assets,
    hala_circuit_hardware_promotion_evaluation,
    hala_circuit_hardware_promotion_lane,
    hala_circuit_hardware_promotion_lanes,
    hala_circuit_hardware_promotion_profile_id,
    hala_circuit_hardware_promotion_stage,
    hala_circuit_hardware_promotion_topic,
    hala_circuit_internal_validation_capability_commitments,
    hala_circuit_internal_validation_capability_ids,
    hala_circuit_object_semantic,
    hala_circuit_parameter_semantic,
    hala_circuit_public_capability_commitments,
    hala_circuit_public_capability_ids,
    hala_circuit_public_sample_packages,
    hala_circuit_public_sample_package,
    hala_circuit_result_interpretation_rule,
    hala_circuit_shared_foundation_reuse_point,
    hala_circuit_stage_deliverable,
    hala_circuit_template_assets,
    hala_circuit_template_asset,
    hala_circuit_verify_foundation_assets,
    hala_circuit_write_foundation_asset_document,
    hala_circuit_write_foundation_asset_sync_report_document,
    hala_circuit_write_foundation_asset_sync_report_json_document,
    hala_circuit_write_acceptance_evaluation_document,
    hala_circuit_write_acceptance_evaluation_json_document,
    hala_circuit_write_foundation_assets,
    hala_circuit_workspace_asset_inventory,
    hala_circuit_workspace_asset_inventory_entry,
    hala_circuit_workspace_diagnostic,
    hala_circuit_workspace_diagnostics,
    hala_circuit_workspace_entry,
    hala_circuit_workspace_entry_acceptance_evaluation,
    hala_circuit_workspace_entry_foundation_packet_asset,
    hala_circuit_workspace_entry_id,
    hala_circuit_workspace_entry_integration_target,
    hala_circuit_workspace_entry_integration_targets,
    hala_circuit_workspace_entry_public_sample_package,
    hala_circuit_workspace_entry_public_sample_packages,
    hala_circuit_workspace_entry_route_contract,
    hala_circuit_workspace_entry_route_contracts,
    hala_circuit_workspace_entry_template_asset,
    hala_circuit_workspace_entry_template_assets,
    hala_circuit_workspace_entry_workflow_review_derived_output_deliverable,
    hala_circuit_workspace_entry_workflow_review_derived_output_deliverables,
    hala_circuit_workspace_entry_workflow_review,
    hala_circuit_workspace_entry_workflow_reviews,
    hala_circuit_workspace_route,
    hala_circuit_workspace_routes,
    hala_circuit_workflow_contract,
    hala_circuit_workflow_review_derived_output_deliverable,
    hala_circuit_workflow_review_derived_output_deliverables,
    hala_circuit_workflow_review,
    hala_circuit_workflow_reviews,
)


class CircuitFoundationContractTests(unittest.TestCase):
    def test_foundation_freeze_manifest_preserves_formal_asset_entry_surface(self) -> None:
        manifest = hala_circuit_foundation_manifest()

        self.assertEqual(CIRCUIT_FOUNDATION_FREEZE_MANIFEST, manifest)
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["foundation_packet"]["packet"],
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["packet"],
        )
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["public_sample_packages"],
            manifest["public_sample_packages"],
        )
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["route_contracts"],
            manifest["route_contracts"],
        )
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["workspace_entry"],
            manifest["workspace_entry"],
        )
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["workflow_reviews"],
            manifest["workflow_reviews"],
        )
        self.assertEqual(
            manifest["workflow_reviews"],
            manifest["workspace_entry"]["workflow_reviews"],
        )
        self.assertEqual(
            CIRCUIT_FOUNDATION_FREEZE_MANIFEST["workspace_entry"]["entry_id"],
            "workspace_entry.circuit_schematic_modeling_foundation",
        )

    def test_foundation_asset_document_and_status_helpers_preserve_sync_surface(self) -> None:
        packet = hala_circuit_foundation_packet()
        workspace_entry = hala_circuit_workspace_entry()
        documents = hala_circuit_foundation_asset_documents()
        sync_report = hala_circuit_verify_foundation_assets()

        foundation_document = hala_circuit_foundation_asset_document(
            HALA_CIRCUIT_FOUNDATION_PACKET_ASSET
        )
        workspace_document = hala_circuit_foundation_asset_document(
            HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET
        )

        self.assertEqual(documents[HALA_CIRCUIT_FOUNDATION_PACKET_ASSET], foundation_document)
        self.assertEqual(packet.to_dict(), foundation_document)
        self.assertEqual(documents[HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET], workspace_document)
        self.assertEqual(workspace_entry.to_dict(), workspace_document)

        foundation_status = hala_circuit_foundation_asset_status(
            HALA_CIRCUIT_FOUNDATION_PACKET_ASSET
        )
        workspace_status = hala_circuit_foundation_asset_status(
            HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET
        )
        self.assertIsNotNone(foundation_status)
        self.assertIsNotNone(workspace_status)
        assert foundation_status is not None
        assert workspace_status is not None
        self.assertIn(foundation_status, sync_report.asset_statuses)
        self.assertIn(workspace_status, sync_report.asset_statuses)
        self.assertTrue(foundation_status.exists)
        self.assertTrue(workspace_status.exists)
        self.assertTrue(foundation_status.in_sync)
        self.assertTrue(workspace_status.in_sync)

        self.assertEqual(
            json.loads(
                hala_circuit_foundation_asset_document_read(
                    HALA_CIRCUIT_FOUNDATION_PACKET_ASSET
                )
            ),
            foundation_document,
        )
        self.assertEqual(
            json.loads(
                hala_circuit_foundation_asset_document_read(
                    HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET
                )
            ),
            workspace_document,
        )

        self.assertIsNone(hala_circuit_foundation_asset_document("missing_asset"))
        self.assertIsNone(hala_circuit_foundation_asset_status("missing_asset"))
        with self.assertRaisesRegex(
            KeyError,
            "unknown circuit foundation asset document",
        ):
            hala_circuit_foundation_asset_document_read("missing_asset")

    def test_foundation_asset_write_helpers_preserve_generated_documents(self) -> None:
        documents = hala_circuit_foundation_asset_documents()

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            foundation_path = hala_circuit_write_foundation_asset_document(
                HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
                root=root,
            )

            self.assertEqual(
                json.loads(foundation_path.read_text(encoding="utf-8")),
                documents[HALA_CIRCUIT_FOUNDATION_PACKET_ASSET],
            )
            self.assertFalse(
                (root_path / HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET).exists()
            )

            written_paths = hala_circuit_write_foundation_assets(root=root)
            self.assertEqual(
                written_paths,
                tuple(root_path / asset for asset in documents),
            )
            self.assertEqual(
                json.loads(
                    (root_path / HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET).read_text(
                        encoding="utf-8"
                    )
                ),
                documents[HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET],
            )

            foundation_status = hala_circuit_foundation_asset_status(
                HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
                root=root,
            )
            workspace_status = hala_circuit_foundation_asset_status(
                HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                root=root,
            )
            self.assertIsNotNone(foundation_status)
            self.assertIsNotNone(workspace_status)
            assert foundation_status is not None
            assert workspace_status is not None
            self.assertTrue(foundation_status.in_sync)
            self.assertTrue(workspace_status.in_sync)
            self.assertTrue(hala_circuit_verify_foundation_assets(root=root).in_sync)

            with self.assertRaisesRegex(
                KeyError,
                "unknown circuit foundation asset document",
            ):
                hala_circuit_write_foundation_asset_document("missing_asset", root=root)

    def test_foundation_asset_sync_report_helpers_preserve_text_summary(self) -> None:
        sync_report = hala_circuit_verify_foundation_assets()
        rendered = hala_circuit_foundation_asset_sync_report_format(sync_report)

        self.assertEqual(
            rendered,
            hala_circuit_foundation_asset_sync_report_format(),
        )
        self.assertIn(f"RootPath: {sync_report.root_path}", rendered)
        self.assertIn(f"CheckedAssets: {sync_report.checked_assets}", rendered)
        self.assertIn(
            f"InSync: {'yes' if sync_report.in_sync else 'no'}",
            rendered,
        )
        self.assertIn(
            f"AssetStatus[0]: {HALA_CIRCUIT_FOUNDATION_PACKET_ASSET}",
            rendered,
        )

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            hala_circuit_write_foundation_assets(root=root)
            root_report = hala_circuit_verify_foundation_assets(root=root)
            output_path = root_path / "docs" / "foundation_asset_sync.txt"
            written_path = hala_circuit_write_foundation_asset_sync_report_document(
                output_path,
                root=root,
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                hala_circuit_foundation_asset_sync_report_format(root_report),
            )

    def test_foundation_asset_sync_report_json_helpers_preserve_structured_payload(
        self,
    ) -> None:
        sync_report = hala_circuit_verify_foundation_assets()
        rendered = hala_circuit_foundation_asset_sync_report_format_json(sync_report)

        self.assertEqual(
            rendered,
            hala_circuit_foundation_asset_sync_report_format_json(),
        )
        self.assertEqual(json.loads(rendered), sync_report.to_dict())
        self.assertEqual(
            json.loads(rendered)["asset_statuses"][0]["asset_path"],
            HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        )

        with tempfile.TemporaryDirectory() as root:
            root_path = Path(root)
            hala_circuit_write_foundation_assets(root=root)
            root_report = hala_circuit_verify_foundation_assets(root=root)
            output_path = root_path / "docs" / "foundation_asset_sync.json"
            written_path = (
                hala_circuit_write_foundation_asset_sync_report_json_document(
                    output_path,
                    root=root,
                )
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                hala_circuit_foundation_asset_sync_report_format_json(root_report),
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                root_report.to_dict(),
            )

    def test_capability_id_helpers_match_foundation_packet(self) -> None:
        packet = hala_circuit_foundation_packet()
        public_ids = hala_circuit_public_capability_ids()
        internal_ids = hala_circuit_internal_validation_capability_ids()
        public_commitments = hala_circuit_public_capability_commitments()
        internal_commitments = hala_circuit_internal_validation_capability_commitments()
        commitment_ids = {
            item.capability_id for item in hala_circuit_capability_commitments()
        }

        self.assertEqual(public_ids, packet.public_capabilities)
        self.assertEqual(internal_ids, packet.internal_validation_capabilities)
        self.assertEqual(
            tuple(item.capability_id for item in public_commitments),
            public_ids,
        )
        self.assertEqual(
            tuple(item.capability_id for item in internal_commitments),
            internal_ids,
        )
        self.assertTrue(public_ids)
        self.assertTrue(internal_ids)
        self.assertTrue(set(public_ids).isdisjoint(internal_ids))
        self.assertEqual(commitment_ids, set(public_ids) | set(internal_ids))
        self.assertTrue(
            all(
                item.commitment is HalaCircuitCommitmentLevel.PUBLIC_MAINLINE
                for item in public_commitments
            )
        )
        self.assertTrue(
            all(
                item.commitment is HalaCircuitCommitmentLevel.INTERNAL_VALIDATION
                for item in internal_commitments
            )
        )

    def test_capability_helpers_preserve_commitment_lookup_contract(self) -> None:
        self.assertIn("formal_schematic_object", hala_circuit_public_capability_ids())
        self.assertIn(
            "ltspice_workflow_reference_lane",
            hala_circuit_internal_validation_capability_ids(),
        )

        formal_schematic_object = hala_circuit_capability_commitment(
            "formal_schematic_object"
        )
        self.assertIsNotNone(formal_schematic_object)
        assert formal_schematic_object is not None
        self.assertEqual(
            formal_schematic_object.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertEqual(
            formal_schematic_object.promotion_stage,
            HalaCircuitStage.FOUNDATION_FROZEN,
        )

        ltspice_reference_lane = hala_circuit_capability_commitment(
            "ltspice_workflow_reference_lane"
        )
        self.assertIsNotNone(ltspice_reference_lane)
        assert ltspice_reference_lane is not None
        self.assertEqual(
            ltspice_reference_lane.commitment,
            HalaCircuitCommitmentLevel.INTERNAL_VALIDATION,
        )
        self.assertEqual(
            ltspice_reference_lane.promotion_stage,
            HalaCircuitStage.FIRST_USABLE,
        )

    def test_stage_deliverable_lookup_preserves_frozen_contracts(self) -> None:
        diagnostics_entry = hala_circuit_stage_deliverable(
            "foundation_diagnostics_workspace_entry"
        )
        self.assertIsNotNone(diagnostics_entry)
        assert diagnostics_entry is not None
        self.assertEqual(diagnostics_entry.category, "diagnostics")
        self.assertEqual(
            diagnostics_entry.asset_path,
            "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        )
        self.assertEqual(diagnostics_entry.stage, HalaCircuitStage.FOUNDATION_FROZEN)
        self.assertEqual(
            diagnostics_entry.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )

        public_sample_bundle = hala_circuit_stage_deliverable(
            "foundation_public_sample_bundle"
        )
        self.assertIsNotNone(public_sample_bundle)
        assert public_sample_bundle is not None
        self.assertEqual(public_sample_bundle.category, "public_sample")
        self.assertEqual(
            public_sample_bundle.asset_path,
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        )
        self.assertEqual(
            public_sample_bundle.stage,
            HalaCircuitStage.FOUNDATION_FROZEN,
        )

        solver_snapshot_output = hala_circuit_stage_deliverable(
            "foundation_solver_snapshot_output"
        )
        self.assertIsNotNone(solver_snapshot_output)
        assert solver_snapshot_output is not None
        self.assertEqual(solver_snapshot_output.category, "functional")
        self.assertEqual(
            solver_snapshot_output.asset_path,
            "netlist_solver_cache_package/solver_condition_snapshot",
        )
        self.assertEqual(
            solver_snapshot_output.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )

        self.assertIsNone(hala_circuit_stage_deliverable("missing_deliverable"))

    def test_formal_asset_pack_lookup_preserves_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        result_object_pack = hala_circuit_formal_asset_pack("circuit_result_object_package")
        self.assertIsNotNone(result_object_pack)
        assert result_object_pack is not None
        self.assertEqual(
            result_object_pack.asset_path,
            "circuit_result_object_package",
        )
        self.assertEqual(
            result_object_pack.carrier_objects,
            (
                "schematic_object",
                "connection_topology_table",
                "layout_record",
                "explanation_card",
            ),
        )
        self.assertEqual(
            result_object_pack.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertIn(
            result_object_pack,
            packet.formal_asset_packs,
        )

        regression_pack = hala_circuit_formal_asset_pack(
            "industry_case_regression_sample_package"
        )
        self.assertIsNotNone(regression_pack)
        assert regression_pack is not None
        self.assertEqual(
            regression_pack.contained_assets,
            (
                "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
                "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
                "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            ),
        )
        self.assertEqual(
            regression_pack.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )

        self.assertIsNone(hala_circuit_formal_asset_pack("missing_pack"))

    def test_formal_object_and_object_semantic_lookup_preserve_frozen_contracts(
        self,
    ) -> None:
        packet = hala_circuit_foundation_packet()

        schematic_object = hala_circuit_formal_object("schematic_object")
        self.assertIsNotNone(schematic_object)
        assert schematic_object is not None
        self.assertEqual(
            schematic_object.asset_path,
            "circuit_result_object_package/schematic_object",
        )
        self.assertEqual(
            schematic_object.required_by_workflows,
            (
                "circuit_object_modeling_and_system_boundary_confirmation",
                "device_and_netlist_asset_loading",
                "solver_strategy_and_operating_condition_configuration",
            ),
        )
        self.assertEqual(
            schematic_object.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertIn(schematic_object, packet.formal_objects)

        topology_semantic = hala_circuit_object_semantic("connection_topology_table")
        self.assertIsNotNone(topology_semantic)
        assert topology_semantic is not None
        self.assertEqual(topology_semantic.schema_version, "hala.circuit.schematic.v1")
        self.assertIn("branches", topology_semantic.payload_fields)
        self.assertEqual(
            topology_semantic.workflow_roles,
            (
                "circuit_object_modeling_and_system_boundary_confirmation",
                "device_and_netlist_asset_loading",
                "solver_strategy_and_operating_condition_configuration",
            ),
        )
        self.assertIn(
            "array.tensor_sparse_container",
            topology_semantic.runtime_alignment,
        )
        self.assertIn(topology_semantic, packet.object_semantics)

        self.assertIsNone(hala_circuit_formal_object("missing_object"))
        self.assertIsNone(hala_circuit_object_semantic("missing_object"))

    def test_workflow_contract_lookup_preserves_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        loading_workflow = hala_circuit_workflow_contract(
            "device_and_netlist_asset_loading"
        )
        solver_workflow = hala_circuit_workflow_contract(
            "solver_strategy_and_operating_condition_configuration"
        )
        self.assertIsNotNone(loading_workflow)
        self.assertIsNotNone(solver_workflow)
        assert loading_workflow is not None
        assert solver_workflow is not None
        self.assertEqual(
            loading_workflow.display_name,
            "Device And Netlist Asset Loading",
        )
        self.assertEqual(
            loading_workflow.required_objects,
            (
                "schematic_object",
                "connection_topology_table",
                "layout_record",
                "explanation_card",
            ),
        )
        self.assertEqual(
            loading_workflow.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertEqual(loading_workflow.derived_outputs, ())
        self.assertEqual(
            solver_workflow.derived_outputs,
            ("netlist_solver_cache_package/solver_condition_snapshot",),
        )
        self.assertIn(
            loading_workflow,
            packet.workflows,
        )
        self.assertIn(
            solver_workflow,
            packet.workflows,
        )

        self.assertIsNone(hala_circuit_workflow_contract("missing_workflow"))

    def test_workflow_review_lookup_aggregates_frozen_objects_evidence_and_routes(
        self,
    ) -> None:
        review = hala_circuit_workflow_review("device_and_netlist_asset_loading")
        solver_review = hala_circuit_workflow_review(
            "solver_strategy_and_operating_condition_configuration"
        )
        self.assertIsNotNone(review)
        self.assertIsNotNone(solver_review)
        assert review is not None
        assert solver_review is not None

        self.assertEqual(
            tuple(item.object_id for item in review.required_objects),
            review.workflow.required_objects,
        )
        self.assertEqual(
            tuple(item.object_id for item in review.output_objects),
            review.workflow.outputs,
        )
        self.assertIn(
            "formal_schematic_object",
            tuple(item.capability_id for item in review.supporting_capabilities),
        )
        self.assertEqual(
            tuple(item.template_id for item in review.template_assets),
            (
                "device_library_loading_contract",
                "external_reference_exit",
            ),
        )
        self.assertEqual(
            tuple(item.sample_id for item in review.public_sample_packages),
            ("device_library_rc_filter_repro_bundle",),
        )
        self.assertEqual(
            tuple(item.case_id for item in review.acceptance_cases),
            ("device_library_rc_filter_repro_bundle",),
        )
        self.assertEqual(
            tuple(item.case.case_id for item in review.acceptance_reports),
            ("device_library_rc_filter_repro_bundle",),
        )
        self.assertEqual(
            tuple(route.target for route in review.integration_routes),
            hala_circuit_workspace_entry_integration_targets(),
        )
        self.assertEqual(review.derived_output_deliverables, ())
        self.assertEqual(
            tuple(item.asset_path for item in solver_review.derived_output_deliverables),
            solver_review.workflow.derived_outputs,
        )
        self.assertEqual(
            tuple(item.deliverable_id for item in solver_review.derived_output_deliverables),
            ("foundation_solver_snapshot_output",),
        )
        self.assertEqual(
            review.public_sample_packages[0],
            hala_circuit_public_sample_package(
                "device_library_rc_filter_repro_bundle"
            ),
        )
        self.assertIn(
            "industry_case_regression_sample_package",
            {item.pack_id for item in review.formal_asset_packs},
        )
        self.assertEqual(
            review.diagnostics[-1].code,
            "HALA_CIRCUIT_WORKFLOW_REVIEW_READY",
        )

        self.assertIsNone(hala_circuit_workflow_review("missing_workflow"))

    def test_workflow_review_derived_output_helpers_preserve_solver_snapshot_projection(
        self,
    ) -> None:
        workflow_id = "solver_strategy_and_operating_condition_configuration"
        asset_path = "netlist_solver_cache_package/solver_condition_snapshot"
        solver_review = hala_circuit_workflow_review(workflow_id)

        self.assertIsNotNone(solver_review)
        assert solver_review is not None

        review_deliverables = hala_circuit_workflow_review_derived_output_deliverables(
            workflow_id
        )
        self.assertEqual(
            review_deliverables,
            solver_review.derived_output_deliverables,
        )
        self.assertEqual(
            tuple(item.asset_path for item in review_deliverables),
            (asset_path,),
        )
        self.assertEqual(
            hala_circuit_workflow_review_derived_output_deliverable(
                workflow_id,
                asset_path,
            ),
            review_deliverables[0],
        )
        self.assertEqual(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverables(
                workflow_id
            ),
            review_deliverables,
        )
        self.assertEqual(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverable(
                workflow_id,
                asset_path,
            ),
            review_deliverables[0],
        )
        self.assertEqual(
            hala_circuit_workflow_review_derived_output_deliverables(
                "device_and_netlist_asset_loading"
            ),
            (),
        )
        self.assertEqual(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverables(
                "device_and_netlist_asset_loading"
            ),
            (),
        )
        self.assertEqual(
            hala_circuit_workflow_review_derived_output_deliverables("missing_workflow"),
            (),
        )
        self.assertEqual(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverables(
                "missing_workflow"
            ),
            (),
        )
        self.assertIsNone(
            hala_circuit_workflow_review_derived_output_deliverable(
                workflow_id,
                "missing_asset",
            )
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverable(
                workflow_id,
                "missing_asset",
            )
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_workflow_review_derived_output_deliverable(
                "missing_workflow",
                asset_path,
            )
        )

    def test_workflow_review_helpers_cover_every_frozen_public_workflow(self) -> None:
        reviews = hala_circuit_workflow_reviews()
        review_ids = tuple(review.workflow.workflow_id for review in reviews)

        self.assertEqual(
            review_ids,
            tuple(
                workflow.workflow_id
                for workflow in hala_circuit_foundation_packet().workflows
            ),
        )
        self.assertTrue(
            all(review.public_sample_packages for review in reviews)
        )
        self.assertTrue(
            all(review.acceptance_cases for review in reviews)
        )
        self.assertTrue(
            all(review.integration_routes for review in reviews)
        )

    def test_acceptance_gate_and_case_lookup_preserve_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()

        promotion_gate = hala_circuit_acceptance_gate(
            "hardware_promotion_readiness_baseline"
        )
        self.assertIsNotNone(promotion_gate)
        assert promotion_gate is not None
        self.assertEqual(promotion_gate.metric_id, "min_builtin_performance_score")
        self.assertEqual(promotion_gate.comparator, ">=")
        self.assertEqual(promotion_gate.threshold, 0.6)
        self.assertIn(
            "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
            promotion_gate.evidence_assets,
        )
        self.assertIn(promotion_gate, packet.acceptance_gates)

        solver_case = hala_circuit_acceptance_case("solver_condition_lc_startup_bundle")
        self.assertIsNotNone(solver_case)
        assert solver_case is not None
        self.assertEqual(
            solver_case.workflow_id,
            "solver_strategy_and_operating_condition_configuration",
        )
        self.assertEqual(
            solver_case.asset_path,
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        )
        self.assertEqual(
            solver_case.thresholds,
            {
                "functional_threshold": 0.9,
                "numerical_threshold": 0.99,
                "performance_threshold": 0.6,
            },
        )
        self.assertIn(solver_case, packet.acceptance_cases)

        self.assertIsNone(hala_circuit_acceptance_gate("missing_gate"))
        self.assertIsNone(hala_circuit_acceptance_case("missing_case"))

    def test_template_and_public_sample_lookup_helpers_preserve_frozen_contracts(
        self,
    ) -> None:
        packet = hala_circuit_foundation_packet()

        solver_template = hala_circuit_template_asset("solver_condition_setup_contract")
        self.assertIsNotNone(solver_template)
        assert solver_template is not None
        self.assertEqual(
            solver_template.asset_path,
            "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        )
        self.assertEqual(
            solver_template.commitment,
            HalaCircuitCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertIn(
            solver_template,
            packet.template_assets,
        )

        promotion_template = hala_circuit_template_asset(
            "hardware_promotion_evaluation"
        )
        self.assertIsNotNone(promotion_template)
        assert promotion_template is not None
        self.assertEqual(
            promotion_template.commitment,
            HalaCircuitCommitmentLevel.INTERNAL_VALIDATION,
        )
        self.assertEqual(
            promotion_template.asset_path,
            "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        )

        teaching_sample = hala_circuit_public_sample_package(
            "teaching_voltage_divider_bundle"
        )
        self.assertIsNotNone(teaching_sample)
        assert teaching_sample is not None
        self.assertEqual(
            teaching_sample.bundle_name,
            "teaching_voltage_divider",
        )
        self.assertEqual(
            teaching_sample.workflow_id,
            "circuit_object_modeling_and_system_boundary_confirmation",
        )
        self.assertIn(
            teaching_sample,
            packet.public_sample_packages,
        )

        self.assertIsNone(hala_circuit_template_asset("missing_template"))
        self.assertIsNone(hala_circuit_public_sample_package("missing_sample"))

    def test_shared_foundation_reuse_point_lookup_preserves_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        runtime_error_model = hala_circuit_shared_foundation_reuse_point(
            "runtime_error_model_reuse"
        )
        self.assertIsNotNone(runtime_error_model)
        assert runtime_error_model is not None
        self.assertEqual(runtime_error_model.alignment_key, "runtime_error_model")
        self.assertEqual(
            runtime_error_model.foundation_owner,
            "runtime.error_model",
        )
        self.assertEqual(
            runtime_error_model.written_back_to,
            "02.foundation/runtime_error_model",
        )
        self.assertIn(
            "acceptance_gate_failure_reports",
            runtime_error_model.reusable_artifacts,
        )
        self.assertIn(
            runtime_error_model,
            packet.shared_foundation_reuse_points,
        )
        tensor_sparse_container = hala_circuit_shared_foundation_reuse_point(
            "tensor_sparse_container_reuse"
        )
        self.assertIsNotNone(tensor_sparse_container)
        assert tensor_sparse_container is not None
        self.assertIn(
            "solver_condition_snapshot_asset",
            tensor_sparse_container.reusable_artifacts,
        )

        self.assertIsNone(
            hala_circuit_shared_foundation_reuse_point("missing_reuse_point")
        )

    def test_external_bridge_lookup_preserves_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        bridge = hala_circuit_external_bridge("ltspice_workflow_reference")
        self.assertIsNotNone(bridge)
        assert bridge is not None
        self.assertEqual(bridge.upstream, "LTspice")
        self.assertEqual(
            bridge.commitment,
            HalaCircuitCommitmentLevel.INTERNAL_VALIDATION,
        )
        self.assertIn("self-owned object model", bridge.replacement_plan)
        self.assertIn(bridge, packet.external_bridges)

        self.assertIsNone(hala_circuit_external_bridge("missing_bridge"))

    def test_external_reference_exit_lookup_helpers_preserve_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        plan = hala_circuit_external_reference_exit_plan()
        bridges = hala_circuit_external_reference_exit_bridges()
        diagnostics = hala_circuit_external_reference_exit_diagnostics()
        plan_id = hala_circuit_external_reference_exit_plan_id()
        stage = hala_circuit_external_reference_exit_stage()
        topic = hala_circuit_external_reference_exit_topic()

        self.assertEqual(bridges, plan.bridges)
        self.assertEqual(diagnostics, plan.diagnostics)
        self.assertEqual(plan_id, plan.plan_id)
        self.assertEqual(stage, plan.stage)
        self.assertEqual(topic, plan.topic)
        self.assertEqual(plan_id, "external_reference_exit")
        self.assertIs(stage, HalaCircuitStage.FOUNDATION_FROZEN)
        self.assertIs(stage, packet.stage)
        self.assertEqual(topic, "schematic_modeling")

        ltspice_bridge = hala_circuit_external_reference_exit_bridge(
            "ltspice_workflow_reference"
        )
        self.assertIsNotNone(ltspice_bridge)
        assert ltspice_bridge is not None
        self.assertEqual(ltspice_bridge.upstream, "LTspice")
        self.assertIn("self-owned object model", ltspice_bridge.replacement_plan)
        self.assertEqual(
            ltspice_bridge,
            hala_circuit_external_bridge("ltspice_workflow_reference"),
        )
        self.assertIn(ltspice_bridge, bridges)

        ready_diagnostic = hala_circuit_external_reference_exit_diagnostic(
            "HALA_CIRCUIT_EXTERNAL_REFERENCE_EXIT_READY"
        )
        self.assertEqual(ready_diagnostic, diagnostics[0])
        self.assertEqual(
            ready_diagnostic.context.get("bridge_count"),
            len(bridges),
        )

        self.assertIsNone(
            hala_circuit_external_reference_exit_bridge("missing_bridge")
        )
        self.assertIsNone(
            hala_circuit_external_reference_exit_diagnostic("missing_diagnostic")
        )

    def test_hardware_promotion_lookup_helpers_preserve_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        evaluation = hala_circuit_hardware_promotion_evaluation()
        baseline = hala_circuit_hardware_promotion_baseline()
        evidence_assets = hala_circuit_hardware_promotion_evidence_assets()
        lanes = hala_circuit_hardware_promotion_lanes()
        diagnostics = hala_circuit_hardware_promotion_diagnostics()
        profile_id = hala_circuit_hardware_promotion_profile_id()
        stage = hala_circuit_hardware_promotion_stage()
        topic = hala_circuit_hardware_promotion_topic()

        self.assertEqual(baseline, evaluation.baseline)
        self.assertEqual(evidence_assets, evaluation.evidence_assets)
        self.assertEqual(lanes, evaluation.promotion_lanes)
        self.assertEqual(diagnostics, evaluation.diagnostics)
        self.assertEqual(profile_id, evaluation.profile_id)
        self.assertEqual(stage, evaluation.stage)
        self.assertEqual(topic, evaluation.topic)

        self.assertEqual(
            baseline.path,
            "cpu_baseline",
        )
        self.assertGreaterEqual(
            baseline.accepted_min_performance_score,
            0.6,
        )
        self.assertIn(
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            evidence_assets,
        )
        self.assertEqual(profile_id, "hardware_promotion_evaluation")
        self.assertIs(stage, HalaCircuitStage.FOUNDATION_FROZEN)
        self.assertIs(stage, packet.stage)
        self.assertEqual(topic, "schematic_modeling")

        cuda_lane = hala_circuit_hardware_promotion_lane(
            "cuda_parameter_scan_and_waveform_postprocess_evaluation"
        )
        self.assertIsNotNone(cuda_lane)
        assert cuda_lane is not None
        self.assertEqual(
            cuda_lane.scope,
            "large parameter scan and waveform postprocess path",
        )
        self.assertIn("user-visible throughput", cuda_lane.promotion_rule)
        self.assertIn(cuda_lane.lane_id, packet.hardware_evaluation_lanes)

        ready_diagnostic = hala_circuit_hardware_promotion_diagnostic(
            "HALA_CIRCUIT_HARDWARE_PROMOTION_EVALUATION_READY"
        )
        self.assertEqual(ready_diagnostic, diagnostics[0])
        self.assertEqual(
            ready_diagnostic.context.get("candidate_lane_count"),
            len(lanes),
        )

        self.assertIsNone(hala_circuit_hardware_promotion_lane("missing_lane"))
        self.assertIsNone(
            hala_circuit_hardware_promotion_diagnostic("missing_diagnostic")
        )

    def test_parameter_and_result_rule_lookup_preserve_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()

        passive_initial_state = hala_circuit_parameter_semantic(
            "passive_initial_state"
        )
        self.assertIsNotNone(passive_initial_state)
        assert passive_initial_state is not None
        self.assertEqual(
            passive_initial_state.parameter_keys,
            ("initial_voltage", "initial_current"),
        )
        self.assertEqual(
            passive_initial_state.required_workflows,
            ("solver_strategy_and_operating_condition_configuration",),
        )
        self.assertIn(passive_initial_state, packet.parameter_semantics)

        explanation_rule = hala_circuit_result_interpretation_rule(
            "explanation_card_public_narrative"
        )
        self.assertIsNotNone(explanation_rule)
        assert explanation_rule is not None
        self.assertEqual(explanation_rule.object_id, "explanation_card")
        self.assertIn("public_promises", explanation_rule.required_evidence)
        self.assertIn("runtime.error_model", explanation_rule.diagnostic_tags)
        self.assertIn(explanation_rule, packet.result_interpretation_rules)

        self.assertIsNone(hala_circuit_parameter_semantic("missing_family"))
        self.assertIsNone(hala_circuit_result_interpretation_rule("missing_rule"))

    def test_acceptance_and_diagnostic_lookup_helpers_preserve_frozen_contracts(self) -> None:
        packet = hala_circuit_foundation_packet()
        workspace_entry = hala_circuit_workspace_entry()
        workspace_inventory = hala_circuit_workspace_asset_inventory()
        acceptance_evaluation = hala_circuit_acceptance_evaluation()
        case_reports = hala_circuit_acceptance_case_reports()
        evaluation_diagnostics = hala_circuit_acceptance_evaluation_diagnostics()

        metric = hala_circuit_acceptance_metric("min_builtin_performance_score")
        self.assertIsNotNone(metric)
        assert metric is not None
        self.assertEqual(
            metric,
            workspace_entry.acceptance_evaluation.metrics[
                "min_builtin_performance_score"
            ],
        )
        self.assertEqual(case_reports, acceptance_evaluation.case_reports)
        self.assertEqual(evaluation_diagnostics, acceptance_evaluation.diagnostics)

        solver_case_report = hala_circuit_acceptance_case_report(
            "solver_condition_lc_startup_bundle"
        )
        self.assertIsNotNone(solver_case_report)
        assert solver_case_report is not None
        self.assertEqual(
            solver_case_report,
            acceptance_evaluation.case_reports[-1],
        )
        self.assertEqual(
            solver_case_report.case.workflow_id,
            "solver_strategy_and_operating_condition_configuration",
        )

        self.assertEqual(workspace_inventory, workspace_entry.asset_inventory)

        asset_entry = hala_circuit_workspace_asset_inventory_entry(
            "rsrc/hala-circuit/templates/solver_condition_setup_contract.json"
        )
        self.assertIsNotNone(asset_entry)
        assert asset_entry is not None
        self.assertTrue(asset_entry["exists"])
        self.assertGreater(asset_entry["size_bytes"], 0)
        self.assertTrue(asset_entry["sha256"])
        self.assertEqual(
            asset_entry,
            workspace_inventory[
                "rsrc/hala-circuit/templates/solver_condition_setup_contract.json"
            ],
        )

        self.assertEqual(hala_circuit_foundation_diagnostics(), packet.diagnostics)
        self.assertEqual(hala_circuit_workspace_diagnostics(), workspace_entry.diagnostics)
        self.assertEqual(
            hala_circuit_foundation_diagnostic("HALA_CIRCUIT_FOUNDATION_FROZEN"),
            packet.diagnostics[0],
        )
        self.assertEqual(
            hala_circuit_workspace_diagnostic("HALA_CIRCUIT_WORKSPACE_ENTRY_READY"),
            workspace_entry.diagnostics[-1],
        )
        self.assertEqual(
            hala_circuit_acceptance_evaluation_diagnostic(
                "HALA_CIRCUIT_ACCEPTANCE_EVALUATED"
            ),
            acceptance_evaluation.diagnostics[0],
        )

        self.assertIsNone(hala_circuit_acceptance_metric("missing_metric"))
        self.assertIsNone(hala_circuit_acceptance_case_report("missing_case"))
        self.assertIsNone(
            hala_circuit_acceptance_evaluation_diagnostic("missing_diagnostic")
        )
        self.assertIsNone(hala_circuit_foundation_diagnostic("missing_diagnostic"))
        self.assertIsNone(hala_circuit_workspace_asset_inventory_entry("missing_asset"))
        self.assertIsNone(hala_circuit_workspace_diagnostic("missing_diagnostic"))

    def test_foundation_freeze_gate_collects_stage_blockers(self) -> None:
        gate = hala_circuit_foundation_freeze_gate()

        self.assertEqual(gate.gate_id, "foundation_freeze_gate")
        self.assertEqual(gate.stage, HalaCircuitStage.FOUNDATION_FROZEN)
        self.assertTrue(gate.passed)
        self.assertEqual(gate.public_capability_count, 10)
        self.assertEqual(gate.internal_validation_capability_count, 7)
        self.assertEqual(gate.formal_object_count, 4)
        self.assertEqual(gate.workflow_count, 3)
        self.assertEqual(gate.acceptance_case_count, 3)
        self.assertEqual(gate.shared_reuse_point_count, 5)
        self.assertEqual(gate.integration_target_count, 3)
        self.assertEqual(gate.blocking_diagnostics, ())
        self.assertEqual(
            gate.diagnostics[-1].code,
            "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_READY",
        )
        self.assertEqual(
            hala_circuit_foundation_freeze_gate_diagnostics(),
            gate.diagnostics,
        )
        self.assertEqual(
            hala_circuit_foundation_freeze_gate_diagnostic(
                "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_READY"
            ),
            gate.diagnostics[-1],
        )
        self.assertIsNone(
            hala_circuit_foundation_freeze_gate_diagnostic("missing_diagnostic")
        )

    def test_acceptance_evaluation_report_helpers_preserve_summary_and_json(self) -> None:
        evaluation = hala_circuit_acceptance_evaluation()
        rendered = hala_circuit_acceptance_evaluation_format(evaluation)
        rendered_json = hala_circuit_acceptance_evaluation_format_json(evaluation)

        self.assertEqual(
            rendered,
            hala_circuit_acceptance_evaluation_format(),
        )
        self.assertIn(
            f"Passed: {'yes' if evaluation.passed else 'no'}",
            rendered,
        )
        self.assertIn(
            f"Metrics: {len(evaluation.metrics)}",
            rendered,
        )
        self.assertIn(
            "Metric[min_builtin_performance_score]: 0.93",
            rendered,
        )
        self.assertIn(
            "CaseReport[2]: solver_condition_lc_startup_bundle accepted=yes",
            rendered,
        )
        self.assertIn(
            "Diagnostic[0]: HALA_CIRCUIT_ACCEPTANCE_EVALUATED severity=info",
            rendered,
        )
        self.assertEqual(json.loads(rendered_json), evaluation.to_dict())

        with tempfile.TemporaryDirectory() as temp_dir:
            root_path = Path(temp_dir)
            text_path = root_path / "docs" / "acceptance_evaluation.txt"
            json_path = root_path / "docs" / "acceptance_evaluation.json"

            written_text_path = hala_circuit_write_acceptance_evaluation_document(
                text_path,
                evaluation,
            )
            written_json_path = hala_circuit_write_acceptance_evaluation_json_document(
                json_path,
                evaluation,
            )

            self.assertEqual(written_text_path, text_path)
            self.assertEqual(written_json_path, json_path)
            self.assertEqual(
                written_text_path.read_text(encoding="utf-8"),
                rendered,
            )
            self.assertEqual(
                json.loads(written_json_path.read_text(encoding="utf-8")),
                evaluation.to_dict(),
            )

    def test_workspace_route_lookup_preserves_frozen_integration_entrypoints(self) -> None:
        packet = hala_circuit_foundation_packet()
        workspace_entry = hala_circuit_workspace_entry()

        entry_id = hala_circuit_workspace_entry_id()
        foundation_packet_asset = (
            hala_circuit_workspace_entry_foundation_packet_asset()
        )
        integration_targets = hala_circuit_workspace_entry_integration_targets()

        self.assertEqual(entry_id, workspace_entry.entry_id)
        self.assertEqual(entry_id, packet.workspace_entry_id)
        self.assertEqual(
            entry_id,
            "workspace_entry.circuit_schematic_modeling_foundation",
        )
        self.assertEqual(
            foundation_packet_asset,
            workspace_entry.foundation_packet_asset,
        )
        self.assertEqual(
            foundation_packet_asset,
            HALA_CIRCUIT_FOUNDATION_PACKET_ASSET,
        )
        self.assertEqual(integration_targets, workspace_entry.integration_targets)
        self.assertEqual(integration_targets, packet.integration_targets)
        self.assertEqual(
            integration_targets,
            (
                "desktop_shell.workspace",
                "task_scheduler",
                "project_space",
            ),
        )
        self.assertEqual(
            hala_circuit_workspace_entry_integration_target("task_scheduler"),
            "task_scheduler",
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_integration_target("missing_target")
        )

        desktop_route = hala_circuit_workspace_route(
            "circuit.schematic.desktop_workspace_entry"
        )
        self.assertIsNotNone(desktop_route)
        assert desktop_route is not None
        self.assertEqual(desktop_route.target, "desktop_shell.workspace")
        self.assertEqual(desktop_route.entry_target, "hala.workspace.schematic")
        self.assertEqual(desktop_route.package_id, "circuit_result_object_package")
        self.assertEqual(
            desktop_route.required_objects,
            (
                "schematic_object",
                "connection_topology_table",
                "layout_record",
                "explanation_card",
            ),
        )
        self.assertIn(desktop_route, packet.route_contracts)

        scheduler_route = hala_circuit_workspace_route(
            "circuit.schematic.task_scheduler_entry"
        )
        self.assertIsNotNone(scheduler_route)
        assert scheduler_route is not None
        self.assertEqual(scheduler_route.target, "task_scheduler")
        self.assertEqual(
            scheduler_route.diagnostic_tags,
            (
                "scheduler_entry_ready",
                "formal_objects_frozen",
                "public_mainline",
            ),
        )

        self.assertIsNone(hala_circuit_workspace_route("missing_route"))

    def test_workspace_entry_accessor_helpers_preserve_frozen_workspace_payloads(
        self,
    ) -> None:
        workspace_entry = hala_circuit_workspace_entry()

        route_contracts = hala_circuit_workspace_entry_route_contracts()
        public_sample_packages = hala_circuit_workspace_entry_public_sample_packages()
        template_assets = hala_circuit_workspace_entry_template_assets()
        acceptance_evaluation = hala_circuit_workspace_entry_acceptance_evaluation()
        workflow_reviews = hala_circuit_workspace_entry_workflow_reviews()

        self.assertEqual(route_contracts, workspace_entry.route_contracts)
        self.assertEqual(route_contracts, hala_circuit_workspace_routes())
        self.assertEqual(
            hala_circuit_workspace_entry_route_contract(
                "circuit.schematic.project_space_entry"
            ),
            hala_circuit_workspace_route("circuit.schematic.project_space_entry"),
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_route_contract("missing_route")
        )

        self.assertEqual(
            public_sample_packages,
            workspace_entry.public_sample_packages,
        )
        self.assertEqual(
            public_sample_packages,
            hala_circuit_public_sample_packages(),
        )
        self.assertEqual(
            hala_circuit_workspace_entry_public_sample_package(
                "device_library_rc_filter_repro_bundle"
            ),
            hala_circuit_public_sample_package(
                "device_library_rc_filter_repro_bundle"
            ),
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_public_sample_package("missing_sample")
        )

        self.assertEqual(template_assets, workspace_entry.template_assets)
        self.assertEqual(template_assets, hala_circuit_template_assets())
        self.assertEqual(
            hala_circuit_workspace_entry_template_asset(
                "solver_condition_setup_contract"
            ),
            hala_circuit_template_asset("solver_condition_setup_contract"),
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_template_asset("missing_template")
        )

        self.assertEqual(
            acceptance_evaluation,
            workspace_entry.acceptance_evaluation,
        )
        self.assertEqual(
            acceptance_evaluation,
            hala_circuit_acceptance_evaluation(),
        )

        self.assertEqual(workflow_reviews, workspace_entry.workflow_reviews)
        self.assertEqual(workflow_reviews, hala_circuit_workflow_reviews())
        self.assertEqual(
            hala_circuit_workspace_entry_workflow_review(
                "device_and_netlist_asset_loading"
            ),
            hala_circuit_workflow_review("device_and_netlist_asset_loading"),
        )
        solver_review = hala_circuit_workspace_entry_workflow_review(
            "solver_strategy_and_operating_condition_configuration"
        )
        self.assertIsNotNone(solver_review)
        assert solver_review is not None
        self.assertEqual(
            solver_review.workflow.derived_outputs,
            ("netlist_solver_cache_package/solver_condition_snapshot",),
        )
        self.assertIsNone(
            hala_circuit_workspace_entry_workflow_review("missing_workflow")
        )


if __name__ == "__main__":
    unittest.main()
