import io
import struct
import tempfile
import unittest
import wave
from pathlib import Path

import hala.signal as signal_api
from hala.signal import (
    signal_acceptance_case_by_id,
    signal_acceptance_gates,
    signal_acceptance_report,
    signal_acceptance_suite,
    signal_acceptance_threshold_profile,
    signal_capability_commitment,
    signal_capability_commitments,
    signal_compare_generated_to_shipped_assets,
    signal_delivery_checklist,
    signal_delivery_checklist_item,
    signal_delivery_coverage,
    signal_external_bridge_plan,
    signal_foundation_integrity_report,
    signal_foundation_is_consistent,
    signal_foundation_packet,
    signal_first_usable_readiness_report,
    signal_formal_object_routes,
    signal_formal_objects,
    signal_integration_records_for_asset,
    signal_integration_records_from_wav_memory,
    signal_load_acceptance_asset,
    signal_load_formal_asset,
    signal_load_formal_object,
    signal_public_sample_integration_record_batches,
    signal_result_object_pack_for_asset,
    signal_native_contract_surface,
    signal_native_acceptance_gates_from_abi,
    signal_native_acceptance_cases_from_abi,
    signal_native_acceptance_threshold_profile_from_abi,
    signal_native_asset_route_surface,
    signal_native_asset_route_surface_from_abi,
    signal_native_acceptance_case_by_id_from_abi,
    signal_native_bridge_probe,
    signal_native_capability_commitment_from_abi,
    signal_native_capability_commitments_from_abi,
    signal_native_contract_surface_from_abi,
    signal_native_delivery_checklist_item_from_abi,
    signal_native_delivery_checklist_from_abi,
    signal_native_external_bridge_plan_from_abi,
    signal_native_foundation_integrity_report_from_abi,
    signal_native_first_usable_readiness_report_from_abi,
    signal_native_formal_object_from_abi,
    signal_native_formal_objects_from_abi,
    signal_native_acceptance_gate_from_abi,
    signal_native_relationship_contract_from_abi,
    signal_native_relationship_contracts_from_abi,
    signal_native_shared_foundation_alignment_from_abi,
    signal_native_stage_deliverable_from_abi,
    signal_native_stage_deliverables_from_abi,
    signal_native_template_asset_from_abi,
    signal_native_template_assets_from_abi,
    signal_native_user_role_profile_from_abi,
    signal_native_user_role_profiles_from_abi,
    signal_native_workflow_contract_from_abi,
    signal_native_workflow_contracts_from_abi,
    signal_native_load_formal_object_from_stream_file,
    signal_native_load_formal_object_from_wav_file,
    signal_native_load_formal_object_from_wav_memory,
    signal_native_workspace_records_for_asset,
    signal_native_workspace_records_from_stream_file,
    signal_native_workspace_records_from_wav_file,
    signal_native_workspace_records_from_wav_memory,
    signal_native_public_sample_workspace_record_batches,
    signal_native_result_object_pack_for_asset,
    signal_native_result_object_pack_from_stream_file,
    signal_native_result_object_pack_from_wav_file,
    signal_native_result_object_pack_from_wav_memory,
    signal_native_source_contract_snapshot,
    signal_native_workflow_bundle_for_asset,
    signal_native_workflow_bundle_from_stream_file,
    signal_native_workflow_bundle_from_wav_file,
    signal_native_workflow_bundle_from_wav_memory,
    signal_native_modeling_workflow_bundle_for_asset,
    signal_native_modeling_workflow_bundle_from_stream_file,
    signal_native_modeling_workflow_bundle_from_wav_file,
    signal_native_modeling_workflow_bundle_from_wav_memory,
    signal_native_ingestion_workflow_bundle_for_asset,
    signal_native_ingestion_workflow_bundle_from_stream_file,
    signal_native_ingestion_workflow_bundle_from_wav_file,
    signal_native_ingestion_workflow_bundle_from_wav_memory,
    signal_native_algorithm_workflow_bundle_for_asset,
    signal_native_algorithm_workflow_bundle_from_stream_file,
    signal_native_algorithm_workflow_bundle_from_wav_file,
    signal_native_algorithm_workflow_bundle_from_wav_memory,
    signal_native_foundation_parity_report,
    signal_native_promotion_helper_surface,
    signal_native_public_roundtrip_report,
    signal_native_load_wav_file,
    signal_native_load_wav_memory,
    signal_native_stream_load_file,
    signal_internal_validation_capabilities,
    signal_public_sample_workspace_record_batches,
    signal_public_sample_ids,
    signal_reference_profiles,
    signal_relationship_contract,
    signal_relationship_contracts,
    signal_sample_asset_route_find,
    signal_shared_foundation_alignment,
    signal_stage_deliverable,
    signal_stage_deliverables,
    signal_template_assets,
    signal_user_role_profile,
    signal_user_role_profiles,
    signal_workflow_bundle_for_asset,
    signal_workflow_contracts,
    signal_workspace_entry,
    signal_workspace_records_for_asset,
    signal_modeling_workflow_bundle_for_asset,
    signal_ingestion_workflow_bundle_for_asset,
    signal_algorithm_workflow_bundle_for_asset,
    signal_result_object_pack,
)


def _build_test_wav_bytes(*, sample_rate: int = 8000) -> bytes:
    samples = (0, 8192, -8192, 16384, -16384, 4096, -4096, 0)
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(sample_rate)
        handle.writeframes(struct.pack("<" + "h" * len(samples), *samples))
    return buffer.getvalue()


def _write_test_wav(path: Path, *, sample_rate: int = 8000) -> None:
    path.write_bytes(_build_test_wav_bytes(sample_rate=sample_rate))


class SignalFoundationContractsTest(unittest.TestCase):
    def test_native_contract_bridge_exposes_frozen_surface_and_reports(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.contract_bridge_ready:
            self.skipTest("signal native contract bridge is unavailable in the current process")

        self.assertEqual(
            signal_native_contract_surface_from_abi(),
            signal_native_contract_surface(),
        )
        self.assertEqual(
            signal_native_foundation_integrity_report_from_abi(),
            signal_foundation_integrity_report(),
        )
        self.assertEqual(
            signal_native_first_usable_readiness_report_from_abi(),
            signal_first_usable_readiness_report(),
        )

    def test_native_contract_bridge_exposes_frozen_supporting_helpers(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.contract_bridge_ready:
            self.skipTest("signal native contract bridge is unavailable in the current process")

        self.assertEqual(
            signal_native_acceptance_threshold_profile_from_abi(),
            signal_acceptance_threshold_profile(),
        )
        self.assertEqual(
            signal_native_asset_route_surface_from_abi(),
            signal_native_asset_route_surface(),
        )
        self.assertEqual(
            signal_native_external_bridge_plan_from_abi(),
            signal_external_bridge_plan(),
        )
        self.assertEqual(
            signal_native_shared_foundation_alignment_from_abi(),
            signal_shared_foundation_alignment(),
        )
        self.assertEqual(
            signal_native_stage_deliverables_from_abi(),
            signal_stage_deliverables(),
        )

    def test_native_contract_bridge_exposes_frozen_formal_and_acceptance_queries(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.contract_bridge_ready:
            self.skipTest("signal native contract bridge is unavailable in the current process")

        self.assertEqual(
            signal_native_formal_objects_from_abi(),
            signal_formal_objects(),
        )
        self.assertEqual(
            signal_native_workflow_contracts_from_abi(),
            signal_workflow_contracts(),
        )
        self.assertEqual(
            signal_native_acceptance_gates_from_abi(),
            signal_acceptance_gates(),
        )
        self.assertEqual(
            signal_native_acceptance_cases_from_abi(),
            signal_acceptance_suite(),
        )
        self.assertEqual(
            signal_native_template_assets_from_abi(),
            signal_template_assets(),
        )

    def test_native_contract_bridge_exposes_frozen_contract_collections(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.contract_bridge_ready:
            self.skipTest("signal native contract bridge is unavailable in the current process")

        self.assertEqual(
            signal_native_capability_commitments_from_abi(),
            signal_capability_commitments(),
        )
        self.assertEqual(
            signal_native_relationship_contracts_from_abi(),
            signal_relationship_contracts(),
        )
        self.assertEqual(
            signal_native_delivery_checklist_from_abi(),
            signal_delivery_checklist(),
        )
        self.assertEqual(
            signal_native_user_role_profiles_from_abi(),
            signal_user_role_profiles(),
        )

    def test_native_contract_bridge_exposes_contract_lookup_helpers(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.contract_bridge_ready:
            self.skipTest("signal native contract bridge is unavailable in the current process")

        self.assertEqual(
            signal_native_formal_object_from_abi("signal_object"),
            signal_formal_objects()[0],
        )
        self.assertIsNone(signal_native_formal_object_from_abi("missing_object"))

        self.assertEqual(
            signal_native_workflow_contract_from_abi("signal_object_modeling_and_sampling_boundary_confirmation"),
            signal_workflow_contracts()[0],
        )
        self.assertIsNone(signal_native_workflow_contract_from_abi("missing_workflow"))

        self.assertEqual(
            signal_native_acceptance_gate_from_abi("functional_object_coverage"),
            signal_acceptance_gates()[0],
        )
        self.assertIsNone(signal_native_acceptance_gate_from_abi("missing_gate"))

        self.assertEqual(
            signal_native_template_asset_from_abi("discrete_signal_teaching_sample"),
            signal_template_assets()[0],
        )
        self.assertIsNone(signal_native_template_asset_from_abi("missing_template"))

        self.assertEqual(
            signal_native_capability_commitment_from_abi("formal_signal_objects"),
            signal_capability_commitment("formal_signal_objects"),
        )
        self.assertIsNone(signal_native_capability_commitment_from_abi("missing_capability"))

        self.assertEqual(
            signal_native_relationship_contract_from_abi("modeling_workflow_direct_service"),
            signal_relationship_contract("modeling_workflow_direct_service"),
        )
        self.assertIsNone(signal_native_relationship_contract_from_abi("missing_relationship"))

        self.assertEqual(
            signal_native_delivery_checklist_item_from_abi("functional_delivery_bundle"),
            signal_delivery_checklist_item("functional_delivery_bundle"),
        )
        self.assertIsNone(signal_native_delivery_checklist_item_from_abi("missing_delivery"))

        self.assertEqual(
            signal_native_acceptance_case_by_id_from_abi("signal_audio_comm_bpsk_burst"),
            signal_acceptance_case_by_id("signal_audio_comm_bpsk_burst"),
        )
        self.assertIsNone(signal_native_acceptance_case_by_id_from_abi("missing_case"))

        self.assertEqual(
            signal_native_stage_deliverable_from_abi("foundation_workspace_entry"),
            signal_stage_deliverable("foundation_workspace_entry"),
        )
        self.assertIsNone(signal_native_stage_deliverable_from_abi("missing_deliverable"))

        self.assertEqual(
            signal_native_user_role_profile_from_abi("signal_algorithm_engineer"),
            signal_user_role_profile("signal_algorithm_engineer"),
        )
        self.assertIsNone(signal_native_user_role_profile_from_abi("missing_role"))

    def test_native_foundation_parity_report_exposes_rebuild_details_as_typed_fields(self) -> None:
        report = signal_native_foundation_parity_report()

        self.assertEqual(
            report.source_defined_missing_contract_exports,
            tuple(report.native_snapshot.get("source_defined_missing_contract_exports", ())),
        )
        self.assertEqual(
            report.source_contract_files,
            tuple(report.native_snapshot.get("source_contract_files", ())),
        )
        self.assertEqual(
            report.rebuild_recommended,
            bool(report.native_snapshot.get("rebuild_recommended", False)),
        )

        if not report.bridge_ready:
            self.assertEqual(
                report.source_defined_missing_contract_exports,
                report.missing_contract_exports,
            )
            self.assertTrue(report.source_contract_files)
            self.assertTrue(report.rebuild_recommended)
        self.assertEqual(tuple(report.native_snapshot.get("source_mismatched_sections", ())), ())

    def test_native_source_contract_snapshot_matches_frozen_packet_sections(self) -> None:
        packet = signal_foundation_packet()
        source_snapshot = signal_native_source_contract_snapshot()
        source_snapshot_asset = {
            section: list(values)
            for section, values in source_snapshot.items()
        }
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")
        integrity_report = signal_foundation_integrity_report()

        self.assertEqual(source_snapshot["public_capabilities"], packet.public_capabilities)
        self.assertEqual(
            source_snapshot["internal_validation_capabilities"],
            packet.internal_validation_capabilities,
        )
        self.assertEqual(source_snapshot["integration_targets"], packet.integration_targets)
        self.assertEqual(source_snapshot["hardware_evaluation_lanes"], packet.hardware_evaluation_lanes)
        self.assertEqual(source_snapshot["asset_paths"], packet.asset_paths)
        self.assertEqual(source_snapshot["reference_profiles"], packet.reference_profiles)
        self.assertEqual(workspace_asset["native_source_contract_snapshot"], source_snapshot_asset)
        self.assertEqual(stage_manifest["native_source_contract_snapshot"], source_snapshot_asset)
        self.assertEqual(
            integrity_report.checked_native_source_snapshot_sections,
            tuple(source_snapshot),
        )
        self.assertEqual(integrity_report.native_source_mismatched_sections, ())

    def test_native_contract_surface_is_frozen_into_workspace_and_stage_assets(self) -> None:
        surface = signal_native_contract_surface()
        report = signal_native_foundation_parity_report()
        integrity_report = signal_foundation_integrity_report()
        workspace_entry = signal_workspace_entry()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")
        required_route_exports = {
            "hala_signal_wire_version",
            "hala_signal_result_object_pack_route",
            "hala_signal_spectrum_cache_pack_route",
            "hala_signal_audio_regression_pack_route",
            "hala_signal_acceptance_report_route",
            "hala_signal_performance_profile_route",
            "hala_signal_foundation_manifest_route",
            "hala_signal_workspace_entry_route",
            "hala_signal_task_scheduler_route",
            "hala_signal_project_space_route",
        }

        self.assertEqual(workspace_entry.native_contract_surface, surface)
        self.assertEqual(workspace_asset["native_contract_surface"]["contract_id"], surface.contract_id)
        self.assertEqual(
            tuple(workspace_asset["native_contract_surface"]["required_exports"]),
            surface.required_exports,
        )
        self.assertEqual(
            tuple(workspace_asset["native_contract_surface"]["parity_sections"]),
            surface.parity_sections,
        )
        self.assertEqual(
            tuple(stage_manifest["native_contract_surface"]["source_contract_files"]),
            surface.source_contract_files,
        )
        self.assertIn("native_asset_route_surface", surface.parity_sections)
        self.assertIn(
            "native_asset_route_surface",
            tuple(stage_manifest["native_contract_surface"]["parity_sections"]),
        )
        self.assertEqual(integrity_report.checked_native_contract_exports, surface.required_exports)
        self.assertEqual(integrity_report.checked_native_parity_sections, surface.parity_sections)
        self.assertEqual(integrity_report.checked_native_source_contract_files, surface.source_contract_files)
        self.assertTrue(required_route_exports.issubset(set(surface.required_exports)))
        self.assertTrue(set(report.missing_contract_exports).issubset(set(surface.required_exports)))

    def test_native_asset_route_surface_is_frozen_into_workspace_and_stage_assets(self) -> None:
        workspace_entry = signal_workspace_entry()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")
        integrity_report = signal_foundation_integrity_report()

        self.assertEqual(
            workspace_asset["native_asset_route_surface"],
            workspace_entry.native_asset_route_surface.to_dict(),
        )
        self.assertEqual(
            stage_manifest["native_asset_route_surface"],
            workspace_entry.native_asset_route_surface.to_dict(),
        )
        self.assertEqual(
            integrity_report.checked_native_wire_version,
            workspace_entry.native_asset_route_surface.wire_version,
        )
        self.assertEqual(
            workspace_entry.native_asset_route_surface.formal_object_routes,
            signal_formal_object_routes(),
        )
        self.assertEqual(
            workspace_asset["native_asset_route_surface"]["formal_object_routes"],
            signal_formal_object_routes(),
        )
        self.assertEqual(
            stage_manifest["native_asset_route_surface"]["formal_object_routes"],
            signal_formal_object_routes(),
        )
        self.assertEqual(
            workspace_asset["native_asset_route_surface"]["task_scheduler_route"],
            workspace_entry.native_asset_route_surface.task_scheduler_route,
        )
        self.assertEqual(
            workspace_asset["native_asset_route_surface"]["project_space_route"],
            workspace_entry.native_asset_route_surface.project_space_route,
        )
        self.assertEqual(
            stage_manifest["native_asset_route_surface"]["task_scheduler_route"],
            workspace_entry.native_asset_route_surface.task_scheduler_route,
        )
        self.assertEqual(
            stage_manifest["native_asset_route_surface"]["project_space_route"],
            workspace_entry.native_asset_route_surface.project_space_route,
        )

    def test_external_bridge_plan_is_frozen_into_workspace_stage_and_integrity_scope(self) -> None:
        plan = signal_external_bridge_plan()
        integrity_report = signal_foundation_integrity_report()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertEqual(workspace_asset["external_bridge_plan"], plan.to_dict())
        self.assertEqual(stage_manifest["external_bridge_plan"], plan.to_dict())
        self.assertEqual(integrity_report.checked_external_bridge_scope, plan.scope)
        self.assertEqual(integrity_report.checked_external_bridge_exit_conditions, plan.exit_conditions)
        self.assertFalse(workspace_asset["external_bridge_plan"]["blocks_first_usable"])
        self.assertEqual(
            workspace_asset["external_bridge_plan"]["replacement_stage"],
            "first_usable_capability",
        )

    def test_shared_foundation_alignment_is_frozen_into_workspace_entry_and_integrity_scope(self) -> None:
        packet = signal_foundation_packet()
        integrity_report = signal_foundation_integrity_report()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")
        expected_alignment = dict(packet.shared_foundation_alignment)

        self.assertEqual(
            expected_alignment["runtime_error_model"],
            "hala.core.foundation.DiagnosticRecord",
        )
        self.assertEqual(workspace_asset["shared_foundation_alignment"], expected_alignment)
        self.assertEqual(stage_manifest["shared_foundation_alignment"], expected_alignment)
        self.assertEqual(
            integrity_report.checked_shared_foundation_alignment_keys,
            tuple(sorted(expected_alignment)),
        )

    def test_relationship_reference_and_delivery_freezes_stay_in_sync_across_integrity_assets(self) -> None:
        relationships = signal_relationship_contracts()
        references = signal_reference_profiles()
        delivery_coverage = signal_delivery_coverage()
        integrity_report = signal_foundation_integrity_report()
        foundation_freeze = signal_load_formal_asset("foundation_freeze")
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        expected_relationship_ids = tuple(item.relationship_id for item in relationships)
        expected_delivery_categories = tuple(
            key
            for key in delivery_coverage.to_dict()
            if key not in ("public_capabilities", "internal_validation_capabilities")
        )

        self.assertEqual(expected_relationship_ids, tuple(foundation_freeze["relationship_ids"]))
        self.assertEqual(
            expected_relationship_ids,
            tuple(item["relationship_id"] for item in stage_manifest["relationship_matrix"]),
        )
        self.assertEqual(references, tuple(foundation_freeze["reference_profiles"]))
        self.assertEqual(references, tuple(workspace_asset["reference_profiles"]))
        self.assertEqual(delivery_coverage.to_dict(), foundation_freeze["delivery_coverage"])
        self.assertEqual(delivery_coverage.to_dict(), workspace_asset["delivery_coverage"])
        self.assertEqual(delivery_coverage.to_dict(), stage_manifest["delivery_coverage"])
        self.assertEqual(integrity_report.checked_relationship_ids, expected_relationship_ids)
        self.assertEqual(integrity_report.checked_reference_profiles, references)
        self.assertEqual(integrity_report.checked_delivery_categories, expected_delivery_categories)

    def test_internal_validation_capabilities_use_a_single_canonical_field_name(self) -> None:
        capabilities = signal_internal_validation_capabilities()
        packet = signal_foundation_packet()
        foundation_asset = signal_load_formal_asset("foundation_freeze_asset")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertEqual(capabilities, packet.internal_validation_capabilities)
        self.assertEqual(
            tuple(foundation_asset["internal_validation_capabilities"]),
            capabilities,
        )
        self.assertEqual(
            tuple(stage_manifest["internal_validation_capabilities"]),
            capabilities,
        )
        self.assertNotIn("internal_validation_only_capabilities", foundation_asset)
        self.assertNotIn("internal_validation_only_capabilities", stage_manifest)

    def test_workspace_records_for_asset_exposes_formal_objects_and_result_pack_for_whole_machine_entry(self) -> None:
        routes = signal_formal_object_routes()
        records = signal_workspace_records_for_asset("audio_regression_sample")

        self.assertEqual(len(records), 5)
        self.assertEqual(
            tuple(record["artifact_kind"] for record in records),
            (
                "signal_object",
                "sampling_spec_table",
                "time_axis_archive",
                "unit_explanation_card",
                "signal_result_object_pack",
            ),
        )
        self.assertEqual(records[0]["payload"]["asset_path"], routes["signal_object"])
        self.assertEqual(records[1]["payload"]["asset_path"], routes["sampling_spec_table"])
        self.assertEqual(records[2]["payload"]["asset_path"], routes["time_axis_archive"])
        self.assertEqual(records[3]["payload"]["asset_path"], routes["unit_explanation_card"])
        self.assertEqual(
            tuple(records[4]["payload"]["workspace_targets"]),
            ("desktop_shell.workspace", "task_scheduler", "project_space"),
        )

    def test_sample_asset_route_find_resolves_alias_and_path_with_public_filtering(self) -> None:
        public_route = signal_sample_asset_route_find("audio_regression_sample")

        self.assertIsNotNone(public_route)
        assert public_route is not None
        self.assertEqual(public_route.asset_id, "audio_regression_sample")
        self.assertEqual(public_route.case_id, "signal_audio_comm_bpsk_burst")
        self.assertEqual(signal_sample_asset_route_find(public_route.asset_path), public_route)

        internal_route = signal_sample_asset_route_find("sampling_boundary_sample", public_only=False)
        public_boundary_route = signal_sample_asset_route_find("sampling_boundary_sample", public_only=True)

        self.assertIsNotNone(internal_route)
        assert internal_route is not None
        self.assertEqual(internal_route.case_id, "signal_nonuniform_sensor_jitter")
        self.assertIsNotNone(public_boundary_route)
        assert public_boundary_route is not None
        self.assertEqual(public_boundary_route, internal_route)

    def test_external_bridge_plan_exposes_first_usable_gate_on_typed_and_native_contracts(self) -> None:
        plan = signal_external_bridge_plan()
        report = signal_native_foundation_parity_report()

        self.assertFalse(plan.blocks_first_usable)
        self.assertEqual(plan.replacement_stage.value, "first_usable_capability")
        self.assertIn("native_signal_result_object_pack_roundtrip", plan.exit_conditions)

        if report.bridge_ready:
            native_plan = report.native_snapshot["external_bridge_plan"]
            self.assertEqual(plan.blocks_first_usable, native_plan["blocks_first_usable"])
        else:
            self.assertTrue(report.rebuild_recommended)

    def test_first_usable_readiness_report_is_frozen_into_workspace_and_stage_manifest(self) -> None:
        packet = signal_foundation_packet()
        readiness_report = signal_first_usable_readiness_report()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertEqual(readiness_report.current_stage, packet.stage)
        self.assertEqual(readiness_report.target_stage.value, "first_usable_capability")
        self.assertEqual(readiness_report.status, "ready")
        self.assertEqual(readiness_report.pending_promotion_capability_ids, ())
        self.assertEqual(readiness_report.blocking_bridge_ids, ())
        self.assertEqual(readiness_report.missing_delivery_categories, ())
        self.assertEqual(readiness_report.blocking_reasons, ())
        self.assertEqual(readiness_report.public_capability_count, len(packet.public_capabilities))
        self.assertEqual(
            readiness_report.internal_validation_capability_count,
            len(packet.internal_validation_capabilities),
        )
        self.assertEqual(readiness_report.deliverable_count, len(packet.stage_deliverables))
        self.assertEqual(readiness_report.integration_target_count, len(packet.integration_targets))
        self.assertEqual(readiness_report.reference_profile_count, len(packet.reference_profiles))
        self.assertEqual(
            readiness_report.hardware_evaluation_lane_count,
            len(signal_acceptance_threshold_profile().hardware_evaluation_lanes),
        )
        native_evidence = readiness_report.native_promotion_evidence
        direct_native_evidence = signal_native_public_roundtrip_report()
        self.assertEqual(native_evidence.report_id, "signal_native_public_roundtrip_report")
        self.assertEqual(native_evidence.passed, direct_native_evidence.passed)
        self.assertEqual(
            tuple(item.case_id for item in native_evidence.case_reports),
            tuple(item.case_id for item in direct_native_evidence.case_reports),
        )
        if signal_native_bridge_probe().object_bridge_ready:
            self.assertTrue(native_evidence.passed)
            self.assertGreater(len(native_evidence.case_reports), 0)
            self.assertLessEqual(
                native_evidence.max_roundtrip_relative_error,
                signal_acceptance_threshold_profile().roundtrip_relative_error,
            )
            self.assertTrue(all(item.metadata_stable for item in native_evidence.case_reports))
        self.assertEqual(workspace_asset["first_usable_readiness_report"], readiness_report.to_dict())
        self.assertEqual(stage_manifest["first_usable_readiness_report"], readiness_report.to_dict())

    def test_native_promotion_helper_surface_is_frozen_into_workspace_and_stage_manifest(self) -> None:
        helper_surface = signal_native_promotion_helper_surface()
        workspace_asset = signal_load_formal_asset("workspace_entry")
        stage_manifest = signal_load_formal_asset("stage_manifest")

        self.assertEqual(helper_surface.surface_id, "signal_native_promotion_helper_surface")
        self.assertEqual(
            helper_surface.loader_entrypoint_ids,
            (
                "signal_native_stream_load_file",
                "signal_native_load_wav_file",
                "signal_native_load_wav_memory",
            ),
        )
        self.assertEqual(
            helper_surface.asset_helper_ids,
            (
                "signal_native_load_acceptance_asset",
                "signal_native_load_formal_object",
                "signal_native_result_object_pack_for_asset",
                "signal_native_workspace_records_for_asset",
                "signal_native_workflow_bundle_for_asset",
                "signal_native_modeling_workflow_bundle_for_asset",
                "signal_native_ingestion_workflow_bundle_for_asset",
                "signal_native_algorithm_workflow_bundle_for_asset",
            ),
        )
        self.assertEqual(
            helper_surface.stream_file_helper_ids,
            (
                "signal_native_load_formal_object_from_stream_file",
                "signal_native_result_object_pack_from_stream_file",
                "signal_native_workspace_records_from_stream_file",
                "signal_native_workflow_bundle_from_stream_file",
                "signal_native_modeling_workflow_bundle_from_stream_file",
                "signal_native_ingestion_workflow_bundle_from_stream_file",
                "signal_native_algorithm_workflow_bundle_from_stream_file",
            ),
        )
        self.assertEqual(
            helper_surface.wav_file_helper_ids,
            (
                "signal_native_load_formal_object_from_wav_file",
                "signal_native_result_object_pack_from_wav_file",
                "signal_native_workspace_records_from_wav_file",
                "signal_native_workflow_bundle_from_wav_file",
                "signal_native_modeling_workflow_bundle_from_wav_file",
                "signal_native_ingestion_workflow_bundle_from_wav_file",
                "signal_native_algorithm_workflow_bundle_from_wav_file",
            ),
        )
        self.assertEqual(
            helper_surface.wav_memory_helper_ids,
            (
                "signal_native_load_formal_object_from_wav_memory",
                "signal_native_result_object_pack_from_wav_memory",
                "signal_native_workspace_records_from_wav_memory",
                "signal_native_workflow_bundle_from_wav_memory",
                "signal_native_modeling_workflow_bundle_from_wav_memory",
                "signal_native_ingestion_workflow_bundle_from_wav_memory",
                "signal_native_algorithm_workflow_bundle_from_wav_memory",
            ),
        )
        self.assertEqual(
            helper_surface.formal_object_ids,
            tuple(item.object_id for item in signal_formal_objects()),
        )
        self.assertEqual(
            helper_surface.workflow_ids,
            tuple(item.workflow_id for item in signal_workflow_contracts()),
        )
        for helper_id in (
            helper_surface.loader_entrypoint_ids
            + helper_surface.asset_helper_ids
            + helper_surface.stream_file_helper_ids
            + helper_surface.wav_file_helper_ids
            + helper_surface.wav_memory_helper_ids
        ):
            with self.subTest(helper_id=helper_id):
                self.assertTrue(callable(getattr(signal_api, helper_id, None)))

        self.assertEqual(workspace_asset["native_promotion_helper_surface"], helper_surface.to_dict())
        self.assertEqual(stage_manifest["native_promotion_helper_surface"], helper_surface.to_dict())

    def test_contract_lookup_helpers_match_frozen_packet(self) -> None:
        packet = signal_foundation_packet()
        capability = signal_capability_commitment("formal_signal_objects")
        relationship = signal_relationship_contract("modeling_workflow_direct_service")
        delivery = signal_delivery_checklist_item("functional_delivery_bundle")
        deliverable = signal_stage_deliverable("foundation_workspace_entry")
        profile = signal_user_role_profile("signal_algorithm_engineer")

        self.assertEqual(capability, packet.capability_commitments[0])
        assert capability is not None
        self.assertEqual(capability.display_name, "Formal Signal Objects")
        self.assertIsNone(signal_capability_commitment("missing_capability"))

        self.assertEqual(relationship, packet.relationship_contracts[0])
        assert relationship is not None
        self.assertEqual(
            relationship.counterpart_id,
            "signal_object_modeling_and_sampling_boundary_confirmation",
        )
        self.assertIsNone(signal_relationship_contract("missing_relationship"))

        self.assertEqual(delivery, packet.delivery_checklist[0])
        assert delivery is not None
        self.assertEqual(
            delivery.acceptance_gates,
            ("functional_object_coverage", "workflow_closure"),
        )
        self.assertIsNone(signal_delivery_checklist_item("missing_delivery"))

        self.assertEqual(deliverable, packet.stage_deliverables[-1])
        assert deliverable is not None
        self.assertEqual(deliverable.asset_path, "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json")
        self.assertIsNone(signal_stage_deliverable("missing_deliverable"))

        self.assertEqual(profile, packet.user_role_profiles[0])
        assert profile is not None
        self.assertEqual(profile.display_name, "Signal Processing Algorithm Engineer")
        self.assertIsNone(signal_user_role_profile("missing_role"))

    def test_public_sample_assets_load_into_frozen_formal_objects_and_result_pack(self) -> None:
        routes = signal_formal_object_routes()
        packet = signal_foundation_packet()

        expectations = {
            "teaching_sample": {
                "case_id": "signal_teaching_sine_8k",
                "sample_rate": 8000.0,
                "amplitude_unit": "normalized",
                "nonuniform": False,
            },
            "research_sample": {
                "case_id": "signal_research_multitone_fft",
                "sample_rate": 16000.0,
                "amplitude_unit": "volt",
                "nonuniform": False,
            },
            "sampling_boundary_sample": {
                "case_id": "signal_nonuniform_sensor_jitter",
                "sample_rate": 12000.0,
                "amplitude_unit": "volt",
                "nonuniform": True,
            },
            "audio_regression_sample": {
                "case_id": "signal_audio_comm_bpsk_burst",
                "sample_rate": 48000.0,
                "amplitude_unit": "normalized",
                "nonuniform": False,
            },
        }

        for asset_id, expected in expectations.items():
            with self.subTest(asset_id=asset_id):
                signal = signal_load_acceptance_asset(asset_id, source_kind="stream_loader")
                sampling_spec = signal_load_formal_object(asset_id, "sampling_spec_table")
                time_axis = signal_load_formal_object(asset_id, routes["time_axis_archive"])
                units = signal_load_formal_object(asset_id, routes["unit_explanation_card"])
                pack = signal_result_object_pack(signal)

                self.assertEqual(signal.signal_id, expected["case_id"])
                self.assertEqual(signal.sampling_spec.to_dict(), sampling_spec.to_dict())
                self.assertEqual(signal.time_axis.to_dict(), time_axis.to_dict())
                self.assertEqual(signal.units.to_dict(), units.to_dict())
                self.assertEqual(signal.sampling_spec.sample_rate, expected["sample_rate"])
                self.assertEqual(signal.units.amplitude_unit, expected["amplitude_unit"])
                self.assertEqual(signal.time_axis.nonuniform, expected["nonuniform"])
                self.assertEqual(pack.workspace_targets, packet.integration_targets)
                self.assertEqual(
                    pack.workflow_bindings,
                    (
                        "signal_object_modeling_and_sampling_boundary_confirmation",
                        "data_ingestion_and_stream_format_loading",
                        "algorithm_selection_and_chain_configuration",
                    ),
                )
                self.assertEqual(pack.signal.asset_path, routes["signal_object"])

    def test_sampling_boundary_asset_preserves_nonuniform_timeline_across_formal_objects_and_workspace_records(self) -> None:
        routes = signal_formal_object_routes()
        case = signal_acceptance_case_by_id("signal_nonuniform_sensor_jitter")
        signal = signal_load_acceptance_asset("sampling_boundary_sample", source_kind="stream_loader")
        time_axis = signal_load_formal_object("sampling_boundary_sample", routes["time_axis_archive"])
        records = signal_workspace_records_for_asset("sampling_boundary_sample")

        self.assertTrue(signal.time_axis.nonuniform)
        self.assertEqual(signal.time_axis.timestamps, case.timestamps)
        self.assertEqual(time_axis.timestamps, case.timestamps)
        self.assertEqual(
            signal.time_axis.axis_preview,
            case.timestamps[: len(signal.time_axis.axis_preview)],
        )
        self.assertEqual(records[2]["artifact_kind"], "time_axis_archive")
        self.assertEqual(records[2]["payload"]["asset_path"], routes["time_axis_archive"])
        self.assertEqual(tuple(records[2]["payload"]["timestamps"]), case.timestamps)

    def test_asset_helpers_promote_public_assets_into_result_pack_and_workflow_bundles(self) -> None:
        routes = signal_formal_object_routes()
        packet = signal_foundation_packet()
        expected_bindings = (
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        )
        workflow_cases = (
            (
                "teaching_sample",
                signal_modeling_workflow_bundle_for_asset,
                "signal_object_modeling_and_sampling_boundary_confirmation",
                False,
            ),
            (
                "audio_regression_sample",
                signal_ingestion_workflow_bundle_for_asset,
                "data_ingestion_and_stream_format_loading",
                False,
            ),
            (
                "research_sample",
                signal_algorithm_workflow_bundle_for_asset,
                "algorithm_selection_and_chain_configuration",
                True,
            ),
        )

        for asset_id, workflow_builder, workflow_id, expects_cache in workflow_cases:
            with self.subTest(asset_id=asset_id, workflow_id=workflow_id):
                pack = signal_result_object_pack_for_asset(asset_id)
                bundle = workflow_builder(asset_id)

                self.assertEqual(pack.signal.source_kind, "stream_loader")
                self.assertEqual(pack.signal.asset_path, routes["signal_object"])
                self.assertEqual(pack.workspace_targets, packet.integration_targets)
                self.assertEqual(pack.workflow_bindings, expected_bindings)

                self.assertEqual(bundle.workflow_id, workflow_id)
                self.assertEqual(bundle.result_object_pack.signal.source_kind, "stream_loader")
                self.assertEqual(bundle.result_object_pack.signal.asset_path, routes["signal_object"])
                self.assertEqual(bundle.integration_targets, packet.integration_targets)
                self.assertEqual(bundle.result_object_pack.workflow_bindings, expected_bindings)
                self.assertEqual(bundle.spectrum_cache_pack is not None, expects_cache)

    def test_asset_generic_workflow_helper_matches_specialized_entrypoints(self) -> None:
        generic_cases = (
            (
                "teaching_sample",
                "signal_object_modeling_and_sampling_boundary_confirmation",
                signal_modeling_workflow_bundle_for_asset,
            ),
            (
                "audio_regression_sample",
                "data_ingestion_and_stream_format_loading",
                signal_ingestion_workflow_bundle_for_asset,
            ),
            (
                "research_sample",
                "algorithm_selection_and_chain_configuration",
                signal_algorithm_workflow_bundle_for_asset,
            ),
        )

        for asset_id, workflow_id, builder in generic_cases:
            with self.subTest(asset_id=asset_id, workflow_id=workflow_id):
                generic_bundle = signal_workflow_bundle_for_asset(asset_id, workflow_id)
                specialized_bundle = builder(asset_id)

                self.assertEqual(generic_bundle.workflow_id, specialized_bundle.workflow_id)
                self.assertEqual(generic_bundle.display_name, specialized_bundle.display_name)
                self.assertEqual(
                    generic_bundle.result_object_pack.signal.source_kind,
                    specialized_bundle.result_object_pack.signal.source_kind,
                )
                self.assertEqual(
                    generic_bundle.result_object_pack.signal.asset_path,
                    specialized_bundle.result_object_pack.signal.asset_path,
                )
                self.assertEqual(
                    generic_bundle.result_object_pack.workflow_bindings,
                    specialized_bundle.result_object_pack.workflow_bindings,
                )
                self.assertEqual(
                    generic_bundle.spectrum_cache_pack is not None,
                    specialized_bundle.spectrum_cache_pack is not None,
                )

    def test_native_stream_loader_promotes_public_assets_into_result_pack_and_workflow_bundles(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        routes = signal_formal_object_routes()
        packet = signal_foundation_packet()
        expected_bindings = (
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        )
        workflow_cases = (
            (
                "teaching_sample",
                signal_native_modeling_workflow_bundle_for_asset,
                "signal_object_modeling_and_sampling_boundary_confirmation",
                False,
            ),
            (
                "audio_regression_sample",
                signal_native_ingestion_workflow_bundle_for_asset,
                "data_ingestion_and_stream_format_loading",
                False,
            ),
            (
                "research_sample",
                signal_native_algorithm_workflow_bundle_for_asset,
                "algorithm_selection_and_chain_configuration",
                True,
            ),
        )

        for asset_id, workflow_builder, workflow_id, expects_cache in workflow_cases:
            with self.subTest(asset_id=asset_id, workflow_id=workflow_id):
                pack = signal_native_result_object_pack_for_asset(asset_id)
                bundle = workflow_builder(asset_id)

                self.assertEqual(pack.signal.source_kind, "native_stream_loader")
                self.assertEqual(pack.signal.asset_path, routes["signal_object"])
                self.assertEqual(pack.workspace_targets, packet.integration_targets)
                self.assertEqual(pack.workflow_bindings, expected_bindings)

                self.assertEqual(bundle.workflow_id, workflow_id)
                self.assertEqual(bundle.result_object_pack.signal.source_kind, "native_stream_loader")
                self.assertEqual(bundle.result_object_pack.signal.asset_path, routes["signal_object"])
                self.assertEqual(bundle.integration_targets, packet.integration_targets)
                self.assertEqual(bundle.result_object_pack.workflow_bindings, expected_bindings)
                self.assertEqual(bundle.spectrum_cache_pack is not None, expects_cache)

    def test_native_stream_loader_generic_workflow_helper_matches_specialized_entrypoints(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        generic_cases = (
            (
                "teaching_sample",
                "signal_object_modeling_and_sampling_boundary_confirmation",
                signal_native_modeling_workflow_bundle_for_asset,
            ),
            (
                "audio_regression_sample",
                "data_ingestion_and_stream_format_loading",
                signal_native_ingestion_workflow_bundle_for_asset,
            ),
            (
                "research_sample",
                "algorithm_selection_and_chain_configuration",
                signal_native_algorithm_workflow_bundle_for_asset,
            ),
        )

        for asset_id, workflow_id, builder in generic_cases:
            with self.subTest(asset_id=asset_id, workflow_id=workflow_id):
                generic_bundle = signal_native_workflow_bundle_for_asset(asset_id, workflow_id)
                specialized_bundle = builder(asset_id)

                self.assertEqual(generic_bundle.workflow_id, specialized_bundle.workflow_id)
                self.assertEqual(generic_bundle.display_name, specialized_bundle.display_name)
                self.assertEqual(
                    generic_bundle.result_object_pack.signal.source_kind,
                    specialized_bundle.result_object_pack.signal.source_kind,
                )
                self.assertEqual(
                    generic_bundle.result_object_pack.signal.asset_path,
                    specialized_bundle.result_object_pack.signal.asset_path,
                )
                self.assertEqual(
                    generic_bundle.result_object_pack.workflow_bindings,
                    specialized_bundle.result_object_pack.workflow_bindings,
                )
                self.assertEqual(
                    generic_bundle.spectrum_cache_pack is not None,
                    specialized_bundle.spectrum_cache_pack is not None,
                )

    def test_native_stream_loader_workspace_records_follow_public_batch_contract(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        workspace_asset = signal_load_formal_asset("workspace_entry")
        native_records = signal_native_workspace_records_for_asset("audio_regression_sample")
        native_batches = signal_native_public_sample_workspace_record_batches()

        self.assertEqual(
            tuple(record["artifact_kind"] for record in native_records),
            (
                "signal_object",
                "sampling_spec_table",
                "time_axis_archive",
                "unit_explanation_card",
                "signal_result_object_pack",
            ),
        )
        self.assertEqual(native_records[0]["payload"]["source_kind"], "native_stream_loader")
        self.assertEqual(native_records[4]["payload"]["signal"]["source_kind"], "native_stream_loader")
        self.assertEqual(
            [batch["asset_id"] for batch in native_batches],
            [batch["asset_id"] for batch in workspace_asset["public_sample_workspace_record_batches"]],
        )

        for batch in native_batches:
            with self.subTest(asset_id=batch["asset_id"]):
                self.assertEqual(
                    batch["records"],
                    list(signal_native_workspace_records_for_asset(batch["asset_id"])),
                )
                self.assertEqual(batch["records"][0]["payload"]["source_kind"], "native_stream_loader")
                self.assertEqual(
                    batch["records"][4]["payload"]["signal"]["source_kind"],
                    "native_stream_loader",
                )

    def test_native_stream_file_helpers_promote_wav_into_formal_objects_and_workflow_bundles(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        source_kind = "native_wav_ingestion_test"
        with tempfile.TemporaryDirectory() as tmpdir:
            wav_path = Path(tmpdir) / "discrete_ingestion.wav"
            _write_test_wav(wav_path)

            signal = signal_native_stream_load_file(wav_path, source_kind=source_kind)
            sampling_spec = signal_native_load_formal_object_from_stream_file(
                wav_path,
                "sampling_spec_table",
                source_kind=source_kind,
            )
            time_axis = signal_native_load_formal_object_from_stream_file(
                wav_path,
                "time_axis_archive",
                source_kind=source_kind,
            )
            units = signal_native_load_formal_object_from_stream_file(
                wav_path,
                "unit_explanation_card",
                source_kind=source_kind,
            )
            result_pack = signal_native_result_object_pack_from_stream_file(
                wav_path,
                source_kind=source_kind,
            )
            workspace_records = signal_native_workspace_records_from_stream_file(
                wav_path,
                source_kind=source_kind,
            )
            modeling_bundle = signal_native_modeling_workflow_bundle_from_stream_file(
                wav_path,
                source_kind=source_kind,
            )
            ingestion_bundle = signal_native_ingestion_workflow_bundle_from_stream_file(
                wav_path,
                source_kind=source_kind,
            )
            algorithm_bundle = signal_native_algorithm_workflow_bundle_from_stream_file(
                wav_path,
                source_kind=source_kind,
            )
            generic_ingestion_bundle = signal_native_workflow_bundle_from_stream_file(
                wav_path,
                "data_ingestion_and_stream_format_loading",
                source_kind=source_kind,
            )

        self.assertEqual(signal.signal_id, "discrete_ingestion.wav")
        self.assertEqual(signal.name, "discrete_ingestion.wav")
        self.assertEqual(signal.source_kind, source_kind)
        self.assertEqual(signal.sampling_spec.sample_rate, 8000.0)
        self.assertEqual(signal.sampling_spec.num_channels, 1)
        self.assertEqual(signal.units.amplitude_unit, "normalized")
        self.assertEqual(sampling_spec, signal.sampling_spec)
        self.assertEqual(time_axis, signal.time_axis)
        self.assertEqual(units, signal.units)

        self.assertEqual(result_pack.signal.signal_id, signal.signal_id)
        self.assertEqual(result_pack.signal.source_kind, source_kind)
        self.assertEqual(
            result_pack.workflow_bindings,
            (
                "signal_object_modeling_and_sampling_boundary_confirmation",
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
            ),
        )

        self.assertEqual(
            tuple(record["artifact_kind"] for record in workspace_records),
            (
                "signal_object",
                "sampling_spec_table",
                "time_axis_archive",
                "unit_explanation_card",
                "signal_result_object_pack",
            ),
        )
        self.assertEqual(workspace_records[0]["payload"]["source_kind"], source_kind)
        self.assertEqual(workspace_records[4]["payload"]["signal"]["source_kind"], source_kind)

        self.assertEqual(
            modeling_bundle.workflow_id,
            "signal_object_modeling_and_sampling_boundary_confirmation",
        )
        self.assertIsNone(modeling_bundle.spectrum_cache_pack)
        self.assertEqual(
            ingestion_bundle.workflow_id,
            "data_ingestion_and_stream_format_loading",
        )
        self.assertIsNone(ingestion_bundle.spectrum_cache_pack)
        self.assertEqual(
            generic_ingestion_bundle.workflow_id,
            ingestion_bundle.workflow_id,
        )
        self.assertEqual(
            generic_ingestion_bundle.result_object_pack.workflow_bindings,
            ingestion_bundle.result_object_pack.workflow_bindings,
        )
        self.assertEqual(
            algorithm_bundle.workflow_id,
            "algorithm_selection_and_chain_configuration",
        )
        self.assertIsNotNone(algorithm_bundle.spectrum_cache_pack)
        assert algorithm_bundle.spectrum_cache_pack is not None
        self.assertEqual(algorithm_bundle.spectrum_cache_pack.signal_id, signal.signal_id)
        self.assertEqual(algorithm_bundle.result_object_pack.signal.source_kind, source_kind)

    def test_native_wav_memory_helpers_promote_bytes_into_formal_objects_and_workflow_bundles(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        source_kind = "native_wav_memory_ingestion_test"
        wav_bytes = _build_test_wav_bytes()

        signal = signal_native_load_wav_memory(wav_bytes, source_kind=source_kind)
        sampling_spec = signal_native_load_formal_object_from_wav_memory(
            wav_bytes,
            "sampling_spec_table",
            source_kind=source_kind,
        )
        time_axis = signal_native_load_formal_object_from_wav_memory(
            wav_bytes,
            "time_axis_archive",
            source_kind=source_kind,
        )
        units = signal_native_load_formal_object_from_wav_memory(
            wav_bytes,
            "unit_explanation_card",
            source_kind=source_kind,
        )
        result_pack = signal_native_result_object_pack_from_wav_memory(
            wav_bytes,
            source_kind=source_kind,
        )
        workspace_records = signal_native_workspace_records_from_wav_memory(
            wav_bytes,
            source_kind=source_kind,
        )
        modeling_bundle = signal_native_modeling_workflow_bundle_from_wav_memory(
            wav_bytes,
            source_kind=source_kind,
        )
        ingestion_bundle = signal_native_ingestion_workflow_bundle_from_wav_memory(
            wav_bytes,
            source_kind=source_kind,
        )
        algorithm_bundle = signal_native_algorithm_workflow_bundle_from_wav_memory(
            wav_bytes,
            source_kind=source_kind,
        )
        generic_ingestion_bundle = signal_native_workflow_bundle_from_wav_memory(
            wav_bytes,
            "data_ingestion_and_stream_format_loading",
            source_kind=source_kind,
        )

        self.assertEqual(signal.signal_id, "wav_stream")
        self.assertEqual(signal.name, "wav_stream")
        self.assertEqual(signal.source_kind, source_kind)
        self.assertEqual(signal.sampling_spec.sample_rate, 8000.0)
        self.assertEqual(signal.sampling_spec.num_channels, 1)
        self.assertEqual(signal.units.amplitude_unit, "normalized")
        self.assertEqual(sampling_spec, signal.sampling_spec)
        self.assertEqual(time_axis, signal.time_axis)
        self.assertEqual(units, signal.units)

        self.assertEqual(result_pack.signal.signal_id, signal.signal_id)
        self.assertEqual(result_pack.signal.source_kind, source_kind)
        self.assertEqual(
            result_pack.workflow_bindings,
            (
                "signal_object_modeling_and_sampling_boundary_confirmation",
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
            ),
        )

        self.assertEqual(
            tuple(record["artifact_kind"] for record in workspace_records),
            (
                "signal_object",
                "sampling_spec_table",
                "time_axis_archive",
                "unit_explanation_card",
                "signal_result_object_pack",
            ),
        )
        self.assertEqual(workspace_records[0]["payload"]["source_kind"], source_kind)
        self.assertEqual(workspace_records[4]["payload"]["signal"]["source_kind"], source_kind)

        self.assertEqual(
            modeling_bundle.workflow_id,
            "signal_object_modeling_and_sampling_boundary_confirmation",
        )
        self.assertIsNone(modeling_bundle.spectrum_cache_pack)
        self.assertEqual(
            ingestion_bundle.workflow_id,
            "data_ingestion_and_stream_format_loading",
        )
        self.assertIsNone(ingestion_bundle.spectrum_cache_pack)
        self.assertEqual(
            generic_ingestion_bundle.workflow_id,
            ingestion_bundle.workflow_id,
        )
        self.assertEqual(
            generic_ingestion_bundle.result_object_pack.workflow_bindings,
            ingestion_bundle.result_object_pack.workflow_bindings,
        )
        self.assertEqual(
            algorithm_bundle.workflow_id,
            "algorithm_selection_and_chain_configuration",
        )
        self.assertIsNotNone(algorithm_bundle.spectrum_cache_pack)
        assert algorithm_bundle.spectrum_cache_pack is not None
        self.assertEqual(algorithm_bundle.spectrum_cache_pack.signal_id, signal.signal_id)
        self.assertEqual(algorithm_bundle.result_object_pack.signal.source_kind, source_kind)

    def test_native_wav_file_helpers_promote_wav_into_formal_objects_and_workflow_bundles(self) -> None:
        probe = signal_native_bridge_probe()
        if not probe.object_bridge_ready:
            self.skipTest("signal native object bridge is unavailable in the current process")

        source_kind = "native_wav_file_ingestion_test"
        with tempfile.TemporaryDirectory() as tmpdir:
            wav_path = Path(tmpdir) / "discrete_ingestion.wav"
            _write_test_wav(wav_path)

            signal = signal_native_load_wav_file(wav_path, source_kind=source_kind)
            sampling_spec = signal_native_load_formal_object_from_wav_file(
                wav_path,
                "sampling_spec_table",
                source_kind=source_kind,
            )
            time_axis = signal_native_load_formal_object_from_wav_file(
                wav_path,
                "time_axis_archive",
                source_kind=source_kind,
            )
            units = signal_native_load_formal_object_from_wav_file(
                wav_path,
                "unit_explanation_card",
                source_kind=source_kind,
            )
            result_pack = signal_native_result_object_pack_from_wav_file(
                wav_path,
                source_kind=source_kind,
            )
            workspace_records = signal_native_workspace_records_from_wav_file(
                wav_path,
                source_kind=source_kind,
            )
            modeling_bundle = signal_native_modeling_workflow_bundle_from_wav_file(
                wav_path,
                source_kind=source_kind,
            )
            ingestion_bundle = signal_native_ingestion_workflow_bundle_from_wav_file(
                wav_path,
                source_kind=source_kind,
            )
            algorithm_bundle = signal_native_algorithm_workflow_bundle_from_wav_file(
                wav_path,
                source_kind=source_kind,
            )
            generic_ingestion_bundle = signal_native_workflow_bundle_from_wav_file(
                wav_path,
                "data_ingestion_and_stream_format_loading",
                source_kind=source_kind,
            )

        self.assertEqual(signal.signal_id, "discrete_ingestion.wav")
        self.assertEqual(signal.name, "discrete_ingestion.wav")
        self.assertEqual(signal.source_kind, source_kind)
        self.assertEqual(signal.sampling_spec.sample_rate, 8000.0)
        self.assertEqual(signal.sampling_spec.num_channels, 1)
        self.assertEqual(signal.units.amplitude_unit, "normalized")
        self.assertEqual(sampling_spec, signal.sampling_spec)
        self.assertEqual(time_axis, signal.time_axis)
        self.assertEqual(units, signal.units)

        self.assertEqual(result_pack.signal.signal_id, signal.signal_id)
        self.assertEqual(result_pack.signal.source_kind, source_kind)
        self.assertEqual(
            result_pack.workflow_bindings,
            (
                "signal_object_modeling_and_sampling_boundary_confirmation",
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
            ),
        )

        self.assertEqual(
            tuple(record["artifact_kind"] for record in workspace_records),
            (
                "signal_object",
                "sampling_spec_table",
                "time_axis_archive",
                "unit_explanation_card",
                "signal_result_object_pack",
            ),
        )
        self.assertEqual(workspace_records[0]["payload"]["source_kind"], source_kind)
        self.assertEqual(workspace_records[4]["payload"]["signal"]["source_kind"], source_kind)

        self.assertEqual(
            modeling_bundle.workflow_id,
            "signal_object_modeling_and_sampling_boundary_confirmation",
        )
        self.assertIsNone(modeling_bundle.spectrum_cache_pack)
        self.assertEqual(
            ingestion_bundle.workflow_id,
            "data_ingestion_and_stream_format_loading",
        )
        self.assertIsNone(ingestion_bundle.spectrum_cache_pack)
        self.assertEqual(
            generic_ingestion_bundle.workflow_id,
            ingestion_bundle.workflow_id,
        )
        self.assertEqual(
            generic_ingestion_bundle.result_object_pack.workflow_bindings,
            ingestion_bundle.result_object_pack.workflow_bindings,
        )
        self.assertEqual(
            algorithm_bundle.workflow_id,
            "algorithm_selection_and_chain_configuration",
        )
        self.assertIsNotNone(algorithm_bundle.spectrum_cache_pack)
        assert algorithm_bundle.spectrum_cache_pack is not None
        self.assertEqual(algorithm_bundle.spectrum_cache_pack.signal_id, signal.signal_id)
        self.assertEqual(algorithm_bundle.result_object_pack.signal.source_kind, source_kind)

    def test_workspace_entry_asset_freezes_public_sample_workspace_record_batches(self) -> None:
        workspace_asset = signal_load_formal_asset("workspace_entry")
        public_batches = workspace_asset["public_sample_workspace_record_batches"]

        self.assertEqual(
            [item["asset_id"] for item in public_batches],
            [
                "teaching_sample",
                "research_sample",
                "sampling_boundary_sample",
                "audio_regression_sample",
            ],
        )

        for batch in public_batches:
            with self.subTest(asset_id=batch["asset_id"]):
                route = signal_sample_asset_route_find(batch["asset_id"])
                self.assertIsNotNone(route)
                assert route is not None
                self.assertEqual(batch["case_id"], route.case_id)
                self.assertEqual(batch["asset_path"], route.asset_path)
                self.assertEqual(
                    batch["records"],
                    list(signal_workspace_records_for_asset(batch["asset_id"])),
                )
                if batch["asset_id"] == "sampling_boundary_sample":
                    self.assertTrue(batch["records"][2]["payload"]["nonuniform"])

    def test_public_sample_workspace_record_batches_expose_canonical_whole_machine_entry(self) -> None:
        workspace_asset = signal_load_formal_asset("workspace_entry")
        public_batches = signal_public_sample_workspace_record_batches()

        self.assertEqual(
            public_batches,
            tuple(workspace_asset["public_sample_workspace_record_batches"]),
        )

        for batch in public_batches:
            with self.subTest(asset_id=batch["asset_id"]):
                route = signal_sample_asset_route_find(batch["asset_id"])
                self.assertIsNotNone(route)
                assert route is not None
                self.assertEqual(batch["case_id"], route.case_id)
                self.assertEqual(batch["asset_path"], route.asset_path)
                self.assertEqual(
                    batch["records"],
                    list(signal_workspace_records_for_asset(batch["asset_id"])),
                )
                if batch["asset_id"] == "sampling_boundary_sample":
                    self.assertTrue(batch["records"][2]["payload"]["nonuniform"])

    def test_signal_integration_records_are_public_whole_machine_handoff_contracts(self) -> None:
        records = signal_integration_records_for_asset("teaching_sample")

        self.assertEqual(
            tuple(record.target_id for record in records),
            ("desktop_shell.workspace", "task_scheduler", "project_space"),
        )
        self.assertEqual(
            tuple(record.route for record in records),
            (
                "desktop_shell.workspace/discrete_signal_workspace_entry",
                "task_scheduler/discrete_signal_workflow_dispatch",
                "project_space/discrete_signal_artifact_entry",
            ),
        )
        self.assertEqual(
            tuple(record.artifact_kind for record in records),
            ("workspace_entry", "workflow_dispatch", "artifact_entry"),
        )

        workspace_record, scheduler_record, project_record = records
        self.assertEqual(workspace_record.payload["signal_summary"]["signal_id"], "signal_teaching_sine_8k")
        self.assertEqual(len(workspace_record.payload["workspace_records"]), 5)
        self.assertEqual(
            scheduler_record.payload["workflow_ids"],
            [
                "signal_object_modeling_and_sampling_boundary_confirmation",
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
            ],
        )
        self.assertEqual(
            scheduler_record.payload["formal_object_routes"],
            signal_formal_object_routes(),
        )
        self.assertEqual(
            project_record.payload["foundation_manifest_route"],
            "foundation_stage_manifest/discrete_signal_representation",
        )

    def test_public_sample_integration_batches_cover_every_frozen_public_sample(self) -> None:
        batches = signal_public_sample_integration_record_batches()

        self.assertEqual(
            [batch["asset_id"] for batch in batches],
            [
                "teaching_sample",
                "research_sample",
                "sampling_boundary_sample",
                "audio_regression_sample",
            ],
        )
        for batch in batches:
            with self.subTest(asset_id=batch["asset_id"]):
                self.assertEqual(
                    tuple(record["target_id"] for record in batch["records"]),
                    ("desktop_shell.workspace", "task_scheduler", "project_space"),
                )
                self.assertEqual(
                    tuple(record["route"] for record in batch["records"]),
                    (
                        "desktop_shell.workspace/discrete_signal_workspace_entry",
                        "task_scheduler/discrete_signal_workflow_dispatch",
                        "project_space/discrete_signal_artifact_entry",
                    ),
                )

    def test_wav_memory_integration_records_preserve_workflow_dispatch_shape(self) -> None:
        records = signal_integration_records_from_wav_memory(
            _build_test_wav_bytes(),
            source_kind="wav_memory_integration_test",
            workflow_ids=("data_ingestion_and_stream_format_loading",),
        )

        self.assertEqual(
            tuple(record.target_id for record in records),
            ("desktop_shell.workspace", "task_scheduler", "project_space"),
        )
        scheduler_record = records[1]
        self.assertEqual(scheduler_record.payload["workflow_ids"], ["data_ingestion_and_stream_format_loading"])
        self.assertEqual(scheduler_record.payload["signal_summary"]["signal_id"], "wav_stream")
        self.assertEqual(
            scheduler_record.payload["signal_summary"]["source_kind"],
            "wav_memory_integration_test",
        )

    def test_sample_assets_only_declare_delivery_bundles_that_ship_them(self) -> None:
        expectations = {
            "teaching_sample": (
                "functional_delivery_bundle",
                "template_delivery_bundle",
                "public_sample_delivery_bundle",
            ),
            "research_sample": (
                "functional_delivery_bundle",
                "template_delivery_bundle",
                "public_sample_delivery_bundle",
            ),
            "sampling_boundary_sample": ("public_sample_delivery_bundle",),
            "audio_regression_sample": (
                "functional_delivery_bundle",
                "performance_delivery_bundle",
                "template_delivery_bundle",
                "public_sample_delivery_bundle",
            ),
        }

        for asset_id, expected_delivery_ids in expectations.items():
            with self.subTest(asset_id=asset_id):
                asset = signal_load_formal_asset(asset_id)
                self.assertEqual(tuple(asset["delivery_ids"]), expected_delivery_ids)
                if asset_id == "sampling_boundary_sample":
                    self.assertTrue(asset["public"])
                    self.assertIn("public_sample_delivery_bundle", asset["delivery_ids"])
                else:
                    self.assertTrue(asset["public"])
                    self.assertIn("public_sample_delivery_bundle", asset["delivery_ids"])

    def test_acceptance_report_freezes_stage_thresholds_and_public_sample_inventory(self) -> None:
        report = signal_acceptance_report()
        threshold_profile = signal_acceptance_threshold_profile()
        integrity_report = signal_foundation_integrity_report()
        workspace_entry = signal_workspace_entry()

        self.assertTrue(report.passed)
        self.assertTrue(signal_foundation_is_consistent())
        self.assertTrue(integrity_report.passes)
        self.assertEqual(len(report.case_reports), 4)
        self.assertEqual(len(report.evaluations), 4)
        self.assertEqual(threshold_profile.required_formal_objects, 4)
        self.assertEqual(threshold_profile.required_workflows, 3)
        self.assertEqual(threshold_profile.required_asset_routes, 10)
        self.assertEqual(
            signal_public_sample_ids(),
            tuple(case_report.case.case_id for case_report in workspace_entry.public_sample_reports),
        )
        self.assertEqual(workspace_entry.integration_targets, ("desktop_shell.workspace", "task_scheduler", "project_space"))
        audio_case_report = next(
            case_report
            for case_report in report.case_reports
            if case_report.case.case_id == "signal_audio_comm_bpsk_burst"
        )
        self.assertEqual(
            tuple(audio_case_report.case.workflow_lanes),
            (
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
            ),
        )
        self.assertEqual(
            tuple(evaluation.gate.gate_id for evaluation in report.evaluations),
            (
                "functional_object_coverage",
                "workflow_closure",
                "metadata_roundtrip_stability",
                "frozen_baseline_metadata_throughput",
            ),
        )

    def test_generated_assets_stay_identical_to_shipped_foundation_bundle(self) -> None:
        self.assertEqual(
            signal_compare_generated_to_shipped_assets(),
            {"added": [], "removed": [], "changed": []},
        )


if __name__ == "__main__":
    unittest.main()
