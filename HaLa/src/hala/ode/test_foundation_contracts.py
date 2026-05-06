import json
import unittest
from dataclasses import replace
import math
from pathlib import Path
import tempfile
from unittest import mock

import hala.ode as hala_ode
import hala.ode._foundation as ode_foundation_module
from hala.ode._foundation import (
    OdeCommitmentLevel,
    hala_ode_builtin_acceptance_report,
    hala_ode_builtin_workspace_bundle,
    hala_ode_builtin_workspace_records,
    hala_ode_compare_generated_to_shipped_assets,
    hala_ode_foundation_backflow_contract,
    hala_ode_foundation_frozen_cpu_baseline,
    hala_ode_hardware_promotion_evaluation,
    hala_ode_internal_validation_capability_contracts,
    hala_ode_public_capability_contracts,
    hala_ode_validate_builtin_workspace_bundle,
    hala_ode_validate_workspace_entry,
    hala_ode_workspace_entry,
)
from hala.ode.assets import hala_ode_asset


class OdeFoundationContractTests(unittest.TestCase):
    def test_generated_assets_match_shipped_snapshot(self) -> None:
        self.assertEqual(
            hala_ode_compare_generated_to_shipped_assets(),
            {"added": [], "removed": [], "changed": []},
        )

    def test_registry_find_helpers_resolve_frozen_object_workflow_and_capability_contracts(self) -> None:
        self.assertIs(
            hala_ode.hala_ode_formal_object_find,
            ode_foundation_module.hala_ode_formal_object_find,
        )
        self.assertIs(
            hala_ode.hala_ode_workflow_contract_find,
            ode_foundation_module.hala_ode_workflow_contract_find,
        )
        self.assertIs(
            hala_ode.hala_ode_capability_contract_find,
            ode_foundation_module.hala_ode_capability_contract_find,
        )
        self.assertIs(
            hala_ode.hala_ode_workflow_service_binding_find,
            ode_foundation_module.hala_ode_workflow_service_binding_find,
        )

        formal_object = hala_ode.hala_ode_formal_object_find("result_archive")
        workflow = hala_ode.hala_ode_workflow_contract_find(
            "solver_selection_and_error_control"
        )
        capability = hala_ode.hala_ode_capability_contract_find(
            "formal_result_archive"
        )
        service_binding = hala_ode.hala_ode_workflow_service_binding_find(
            "solver_selection_and_error_control"
        )
        teaching_workflow = hala_ode.hala_ode_workflow_contract_find(
            "teaching_example_delivery"
        )
        teaching_binding = hala_ode.hala_ode_workflow_service_binding_find(
            "teaching_example_delivery"
        )
        shooting_workflow = hala_ode.hala_ode_workflow_contract_find(
            "shooting_method_reproduction"
        )
        shooting_binding = hala_ode.hala_ode_workflow_service_binding_find(
            "shooting_method_reproduction"
        )

        self.assertIsNotNone(formal_object)
        self.assertEqual(
            formal_object.asset_path,
            "dynamics_result_object_pack/result_archive",
        )
        self.assertEqual(formal_object.integration_targets, hala_ode_workspace_entry().integration_targets)
        self.assertEqual(workflow.outputs, ("result_archive",))
        self.assertEqual(
            capability.workflows,
            (
                "solver_selection_and_error_control",
                "teaching_example_delivery",
                "shooting_method_reproduction",
            ),
        )
        self.assertEqual(
            service_binding.entrypoints,
            (
                "system_definition_object",
                "initial_value_specification",
                "step_trace_record",
                "result_archive",
            ),
        )
        self.assertEqual(teaching_workflow.required_objects, ("result_archive",))
        self.assertEqual(teaching_workflow.outputs, ("result_archive",))
        self.assertEqual(teaching_binding.entrypoints, ("result_archive",))
        self.assertEqual(shooting_workflow.required_objects, ("result_archive",))
        self.assertEqual(shooting_workflow.outputs, ("result_archive",))
        self.assertEqual(shooting_binding.entrypoints, ("result_archive",))
        self.assertEqual(capability.commitment, OdeCommitmentLevel.PUBLIC_MAINLINE)
        self.assertIsNone(hala_ode.hala_ode_formal_object_find("missing_object"))
        self.assertIsNone(hala_ode.hala_ode_workflow_contract_find("missing_workflow"))
        self.assertIsNone(hala_ode.hala_ode_capability_contract_find("missing_capability"))
        self.assertIsNone(
            hala_ode.hala_ode_workflow_service_binding_find("missing_workflow")
        )

    def test_public_foundation_validator_helpers_resolve_private_implementations(self) -> None:
        self.assertIs(
            hala_ode.hala_ode_validate_foundation_frozen_cpu_baseline,
            ode_foundation_module.hala_ode_validate_foundation_frozen_cpu_baseline,
        )
        self.assertIs(
            hala_ode.hala_ode_validate_hardware_promotion_evaluation,
            ode_foundation_module.hala_ode_validate_hardware_promotion_evaluation,
        )
        self.assertIs(
            hala_ode.hala_ode_validate_performance_metric,
            ode_foundation_module.hala_ode_validate_performance_metric,
        )
        self.assertIs(
            hala_ode.hala_ode_validate_promotion_candidate,
            ode_foundation_module.hala_ode_validate_promotion_candidate,
        )
        self.assertIs(
            hala_ode.hala_ode_validate_foundation_backflow_contract,
            ode_foundation_module.hala_ode_validate_foundation_backflow_contract,
        )
        self.assertIs(
            hala_ode.hala_ode_validate_foundation_packet,
            ode_foundation_module.hala_ode_validate_foundation_packet,
        )

    def test_foundation_packet_validator_accepts_frozen_packet(self) -> None:
        packet = hala_ode.hala_ode_foundation_packet()

        self.assertIs(hala_ode.hala_ode_validate_foundation_packet(packet), packet)

    def test_foundation_packet_validator_rejects_backflow_asset_drift(self) -> None:
        packet = hala_ode.hala_ode_foundation_packet()

        with self.assertRaisesRegex(
            ValueError,
            "foundation_packet.backflow_contract_asset must equal the frozen asset reference "
            "documentation/foundation_backflow_contract.json",
        ):
            hala_ode.hala_ode_validate_foundation_packet(
                replace(
                    packet,
                    backflow_contract_asset="documentation/foundation_backflow_contract_drift.json",
                )
            )

    def test_foundation_backflow_contract_validator_accepts_frozen_contract(self) -> None:
        contract = hala_ode.hala_ode_foundation_backflow_contract()

        self.assertIs(
            hala_ode.hala_ode_validate_foundation_backflow_contract(contract),
            contract,
        )

    def test_foundation_backflow_contract_validator_rejects_topic_drift(self) -> None:
        contract = hala_ode.hala_ode_foundation_backflow_contract()

        with self.assertRaisesRegex(
            ValueError,
            "foundation_backflow_contract.topic must equal the frozen topic "
            "ode_initial_value_problem",
        ):
            hala_ode.hala_ode_validate_foundation_backflow_contract(
                replace(contract, topic="ode_initial_value_problem_drift")
            )

    def test_template_assets_and_public_samples_follow_delivery_workflows(self) -> None:
        teaching_template = hala_ode.hala_ode_template_asset_find("ivp_teaching_sample")
        shooting_template = hala_ode.hala_ode_template_asset_find("shooting_method_reproduction")
        teaching_sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        shooting_sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "bvp_shooting_method_reproduction"
        )

        self.assertIsNotNone(teaching_template)
        self.assertIsNotNone(shooting_template)
        self.assertIsNotNone(teaching_sample)
        self.assertIsNotNone(shooting_sample)
        self.assertEqual(teaching_template.workflow_id, "teaching_example_delivery")
        self.assertEqual(shooting_template.workflow_id, "shooting_method_reproduction")
        self.assertEqual(teaching_sample.workflow_id, teaching_template.workflow_id)
        self.assertEqual(shooting_sample.workflow_id, shooting_template.workflow_id)

    def test_registry_find_helpers_resolve_assets_deliverables_and_external_bridges(self) -> None:
        self.assertIs(
            hala_ode.hala_ode_formal_asset_pack_find,
            ode_foundation_module.hala_ode_formal_asset_pack_find,
        )
        self.assertIs(
            hala_ode.hala_ode_template_asset_find,
            ode_foundation_module.hala_ode_template_asset_find,
        )
        self.assertIs(
            hala_ode.hala_ode_stage_deliverable_find,
            ode_foundation_module.hala_ode_stage_deliverable_find,
        )
        self.assertIs(
            hala_ode.hala_ode_external_bridge_find,
            ode_foundation_module.hala_ode_external_bridge_find,
        )

        asset_pack = hala_ode.hala_ode_formal_asset_pack_find(
            "time_advance_event_cache_pack"
        )
        template = hala_ode.hala_ode_template_asset_find(
            "industrial_regression_case_pack"
        )
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        deliverable = hala_ode.hala_ode_stage_deliverable_find(
            "foundation_workspace_integration_entry"
        )
        bridge = hala_ode.hala_ode_external_bridge_find(
            "temporary_reference_format_bridge"
        )

        self.assertIsNotNone(asset_pack)
        self.assertIsNotNone(template)
        self.assertIsNotNone(sample)
        self.assertIsNotNone(deliverable)
        self.assertIsNotNone(bridge)
        self.assertEqual(
            asset_pack.contained_assets,
            (
                "time_advance_event_cache_pack/initial_value_specification",
                "time_advance_event_cache_pack/step_trace_record",
                "time_advance_event_cache_pack/event_audit_report",
            ),
        )
        self.assertEqual(
            asset_pack.integration_targets,
            hala_ode_workspace_entry().integration_targets,
        )
        self.assertEqual(template.asset_path, sample.asset_path)
        self.assertEqual(deliverable.asset_path, "workspace_entry.json")
        self.assertEqual(hala_ode_asset("workspace_entry")["packet"], "P1-ODE-WORKSPACE-001")
        self.assertEqual(bridge.commitment, OdeCommitmentLevel.INTERNAL_VALIDATION)
        self.assertIn("formal object packs load", bridge.exit_condition)
        self.assertIsNone(hala_ode.hala_ode_formal_asset_pack_find("missing_pack"))
        self.assertIsNone(hala_ode.hala_ode_template_asset_find("missing_template"))
        self.assertIsNone(
            hala_ode.hala_ode_stage_deliverable_find("missing_deliverable")
        )
        self.assertIsNone(hala_ode.hala_ode_external_bridge_find("missing_bridge"))

    def test_builtin_workspace_records_freeze_workspace_bundle_order(self) -> None:
        entry = hala_ode_workspace_entry()
        report = hala_ode_builtin_acceptance_report()
        records = hala_ode_builtin_workspace_records()

        self.assertEqual(len(records), 6 + len(report.public_sample_ids))
        self.assertEqual(records[0]["workspace_entry"], entry.workspace_entry)
        self.assertEqual(records[1]["packet"], entry.foundation_packet.packet)
        self.assertEqual(
            records[2]["asset_path"],
            "documentation/foundation_backflow_contract.json",
        )
        self.assertEqual(
            records[3]["packet"],
            entry.foundation_frozen_cpu_baseline.packet,
        )
        self.assertEqual(
            records[4]["packet"],
            entry.hardware_promotion_evaluation.packet,
        )
        self.assertEqual(records[5]["report_id"], report.report_id)
        self.assertEqual(
            tuple(record["sample_id"] for record in records[6:]),
            report.public_sample_ids,
        )

    def test_builtin_workspace_records_follow_acceptance_report_public_order(self) -> None:
        entry = hala_ode_workspace_entry()
        report = hala_ode_builtin_acceptance_report()
        drifted_report = replace(
            report,
            public_sample_ids=tuple(reversed(report.public_sample_ids)),
        )

        with mock.patch.object(
            ode_foundation_module,
            "hala_ode_workspace_entry",
            return_value=entry,
        ):
            with mock.patch.object(
                ode_foundation_module,
                "hala_ode_builtin_acceptance_report",
                return_value=drifted_report,
            ):
                records = hala_ode_builtin_workspace_records()

        self.assertEqual(
            tuple(record["sample_id"] for record in records[6:]),
            drifted_report.public_sample_ids,
        )

    def test_builtin_workspace_records_reject_mismatched_public_sample_ids(self) -> None:
        entry = hala_ode_workspace_entry()
        report = hala_ode_builtin_acceptance_report()
        drifted_report = replace(
            report,
            public_sample_ids=(
                report.public_sample_ids[0],
                "unknown_sample_id",
            ),
        )

        with mock.patch.object(
            ode_foundation_module,
            "hala_ode_workspace_entry",
            return_value=entry,
        ):
            with mock.patch.object(
                ode_foundation_module,
                "hala_ode_builtin_acceptance_report",
                return_value=drifted_report,
            ):
                with self.assertRaisesRegex(
                    ValueError,
                    "workspace records public sample ids must match "
                    "acceptance_report.public_sample_ids",
                ):
                    hala_ode_builtin_workspace_records()

    def test_builtin_workspace_bundle_binds_frozen_metadata_and_record_order(self) -> None:
        bundle = hala_ode_builtin_workspace_bundle()
        report = hala_ode_builtin_acceptance_report()

        self.assertIs(hala_ode_validate_builtin_workspace_bundle(bundle), bundle)
        self.assertEqual(bundle.bundle_id, "ode_ivp_builtin_workspace_bundle")
        self.assertEqual(
            bundle.asset_path,
            "desktop_shell.workspace/ode_ivp_workspace_bundle",
        )
        self.assertEqual(bundle.public_sample_ids, report.public_sample_ids)
        self.assertEqual(bundle.records, hala_ode_builtin_workspace_records())
        self.assertEqual(
            tuple(record["sample_id"] for record in bundle.records[6:]),
            bundle.public_sample_ids,
        )

    def test_builtin_workspace_bundle_rejects_mismatched_public_sample_ids(self) -> None:
        bundle = hala_ode_builtin_workspace_bundle()
        drifted_bundle = replace(
            bundle,
            public_sample_ids=tuple(reversed(bundle.public_sample_ids)),
        )

        with self.assertRaisesRegex(
            ValueError,
            "workspace_bundle.public_sample_ids must match "
            "acceptance_report.public_sample_ids",
        ):
            hala_ode_validate_builtin_workspace_bundle(drifted_bundle)

    def test_builtin_workspace_bundle_rejects_record_order_drift(self) -> None:
        bundle = hala_ode_builtin_workspace_bundle()
        drifted_records = list(bundle.records)
        drifted_records[6], drifted_records[7] = drifted_records[7], drifted_records[6]

        with self.assertRaisesRegex(
            ValueError,
            "workspace_bundle.records must preserve the frozen workspace bundle ordering",
        ):
            hala_ode_validate_builtin_workspace_bundle(
                replace(bundle, records=tuple(drifted_records))
            )

    def test_workspace_entry_binds_frozen_foundation_packet_asset(self) -> None:
        entry = hala_ode_workspace_entry()
        workspace_asset = hala_ode_asset("workspace_entry")
        foundation_packet_asset = hala_ode_asset("foundation_packet")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(entry.foundation_packet_asset, "foundation_packet.json")
        self.assertEqual(
            workspace_asset["foundation_packet_asset"],
            entry.foundation_packet_asset,
        )
        self.assertEqual(
            foundation_packet_asset["packet"],
            entry.foundation_packet.packet,
        )

    def test_workspace_entry_rejects_mismatched_workspace_packet(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "packet must equal the frozen workspace packet id P1-ODE-WORKSPACE-001",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    packet="P1-ODE-WORKSPACE-DRIFT",
                )
            )

    def test_workspace_entry_rejects_mismatched_workspace_entry_identity(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry.workspace_entry must equal the frozen workspace entry hala.workspace.ode_ivp",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    workspace_entry="hala.workspace.ode_ivp.drift",
                )
            )

    def test_workspace_entry_rejects_mismatched_scheduler_entry_identity(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry.scheduler_entry must equal the frozen scheduler entry "
            "hala.scheduler.ode_ivp",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    scheduler_entry="hala.scheduler.ode_ivp.drift",
                )
            )

    def test_workspace_entry_rejects_mismatched_project_entry_identity(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry.project_entry must equal the frozen project entry hala.project.ode_ivp",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    project_entry="hala.project.ode_ivp.drift",
                )
            )

    def test_workspace_entry_rejects_mismatched_workspace_asset_path(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry.asset_path must equal the frozen asset path "
            "desktop_shell.workspace/ode_ivp_workspace_entry",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    asset_path="desktop_shell.workspace/ode_ivp_workspace_entry_drift",
                )
            )

    def test_workspace_entry_rejects_mismatched_foundation_packet_asset_reference(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "foundation_packet_asset must equal the frozen asset reference foundation_packet.json",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    foundation_packet_asset="acceptance_report.json",
                )
            )

    def test_workspace_entry_rejects_mismatched_foundation_packet_packet_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_packet = replace(
            entry.foundation_packet,
            packet="P1-ODE-FOUNDATION-DRIFT",
        )

        with self.assertRaisesRegex(
            ValueError,
            "foundation_packet.packet must equal the frozen packet id P1-ODE-FOUNDATION-001",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    foundation_packet=drifted_packet,
                )
            )

    def test_workspace_entry_binds_frozen_acceptance_report_asset(self) -> None:
        entry = hala_ode_workspace_entry()
        report = hala_ode_builtin_acceptance_report()
        workspace_asset = hala_ode_asset("workspace_entry")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(entry.acceptance_report_asset, "acceptance_report.json")
        self.assertEqual(
            workspace_asset["acceptance_report_asset"],
            entry.acceptance_report_asset,
        )
        self.assertEqual(
            report.asset_path,
            "desktop_shell.workspace/ode_ivp_acceptance_report",
        )

    def test_workspace_entry_rejects_mismatched_acceptance_report_asset_reference(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "acceptance_report_asset must equal the frozen asset reference acceptance_report.json",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    acceptance_report_asset="foundation_packet.json",
                )
            )

    def test_workspace_entry_rejects_mismatched_acceptance_report_asset_path_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_report = replace(
            hala_ode_builtin_acceptance_report(),
            asset_path="desktop_shell.workspace/ode_ivp_acceptance_report_drift",
        )

        with mock.patch.object(
            ode_foundation_module,
            "hala_ode_builtin_acceptance_report",
            return_value=drifted_report,
        ):
            with self.assertRaisesRegex(
                ValueError,
                "acceptance_report.asset_path must equal the frozen asset path "
                "desktop_shell.workspace/ode_ivp_acceptance_report",
            ):
                hala_ode_validate_workspace_entry(entry)

    def test_workspace_entry_binds_frozen_acceptance_sample_assets(self) -> None:
        entry = hala_ode_workspace_entry()
        workspace_asset = hala_ode_asset("workspace_entry")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            tuple(workspace_asset["acceptance_sample_assets"]),
            entry.acceptance_sample_assets,
        )
        self.assertEqual(
            entry.acceptance_sample_assets,
            tuple(f"{sample.asset_path}.json" for sample in entry.acceptance_samples),
        )

    def test_workspace_entry_rejects_mismatched_acceptance_sample_asset_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_assets = (
            entry.acceptance_sample_assets[1],
            entry.acceptance_sample_assets[0],
            *entry.acceptance_sample_assets[2:],
        )

        with self.assertRaisesRegex(
            ValueError,
            "acceptance_sample_assets must preserve acceptance_samples asset_path order "
            "and json archive names",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    acceptance_sample_assets=drifted_assets,
                )
            )

    def test_workspace_entry_rejects_mismatched_acceptance_public_sample_ordering(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_samples = (
            entry.acceptance_samples[1],
            entry.acceptance_samples[0],
            *entry.acceptance_samples[2:],
        )
        drifted_assets = tuple(f"{sample.asset_path}.json" for sample in drifted_samples)

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry acceptance_samples public ordering must match "
            "acceptance_report.public_sample_ids",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    acceptance_samples=drifted_samples,
                    acceptance_sample_assets=drifted_assets,
                )
            )

    def test_workspace_entry_binds_frozen_workspace_asset_fields(self) -> None:
        entry = hala_ode_workspace_entry()
        workspace_asset = hala_ode_asset("workspace_entry")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            tuple(workspace_asset["integration_targets"]),
            entry.integration_targets,
        )
        self.assertEqual(
            tuple(workspace_asset["frozen_objects"]),
            entry.frozen_objects,
        )

    def test_workspace_entry_rejects_mismatched_workspace_asset_integration_targets(self) -> None:
        entry = hala_ode_workspace_entry()

        def drifted_asset(name: str):
            asset = hala_ode_asset(name)
            if name != "workspace_entry":
                return asset
            return {
                **asset,
                "integration_targets": list(reversed(asset["integration_targets"])),
            }

        with mock.patch("hala.ode.assets.hala_ode_asset", side_effect=drifted_asset):
            with self.assertRaisesRegex(
                ValueError,
                "workspace_entry.integration_targets must match the frozen workspace asset",
            ):
                hala_ode_validate_workspace_entry(entry)

    def test_workspace_entry_rejects_mismatched_workspace_asset_frozen_objects(self) -> None:
        entry = hala_ode_workspace_entry()

        def drifted_asset(name: str):
            asset = hala_ode_asset(name)
            if name != "workspace_entry":
                return asset
            return {
                **asset,
                "frozen_objects": list(reversed(asset["frozen_objects"])),
            }

        with mock.patch("hala.ode.assets.hala_ode_asset", side_effect=drifted_asset):
            with self.assertRaisesRegex(
                ValueError,
                "workspace_entry.frozen_objects must match the frozen workspace asset",
            ):
                hala_ode_validate_workspace_entry(entry)

    def test_workspace_entry_binds_frozen_capability_boundary(self) -> None:
        entry = hala_ode_workspace_entry()
        workspace_asset = hala_ode_asset("workspace_entry")
        foundation_packet_asset = hala_ode_asset("foundation_packet")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            tuple(workspace_asset["public_capabilities"]),
            entry.public_capabilities,
        )
        self.assertEqual(
            tuple(workspace_asset["internal_validation_only_capabilities"]),
            entry.internal_validation_only_capabilities,
        )
        self.assertEqual(
            foundation_packet_asset["public_capabilities"],
            list(entry.foundation_packet.public_capabilities),
        )
        self.assertEqual(
            foundation_packet_asset["internal_validation_only_capabilities"],
            list(entry.foundation_packet.internal_validation_only_capabilities),
        )
        self.assertEqual(
            workspace_asset["capability_contract_count"],
            entry.capability_contract_count,
        )
        self.assertEqual(
            len(foundation_packet_asset["capability_contracts"]),
            entry.capability_contract_count,
        )

    def test_workspace_entry_rejects_mismatched_public_capability_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_capabilities = (
            entry.public_capabilities[1],
            entry.public_capabilities[0],
            *entry.public_capabilities[2:],
        )

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry public_capabilities must match the foundation packet",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    public_capabilities=drifted_capabilities,
                )
            )

    def test_workspace_entry_rejects_mismatched_internal_validation_only_capability_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_capabilities = (
            entry.internal_validation_only_capabilities[1],
            entry.internal_validation_only_capabilities[0],
            *entry.internal_validation_only_capabilities[2:],
        )

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry internal_validation_only_capabilities must match the foundation packet",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    internal_validation_only_capabilities=drifted_capabilities,
                )
            )

    def test_workspace_entry_rejects_mismatched_capability_contract_count(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "capability_contract_count must match the frozen foundation packet",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    capability_contract_count=entry.capability_contract_count - 1,
                )
            )

    def test_workspace_entry_rejects_mismatched_workspace_asset_capability_contract_count(self) -> None:
        entry = hala_ode_workspace_entry()

        def drifted_asset(name: str):
            asset = hala_ode_asset(name)
            if name != "workspace_entry":
                return asset
            return {
                **asset,
                "capability_contract_count": asset["capability_contract_count"] + 1,
            }

        with mock.patch("hala.ode.assets.hala_ode_asset", side_effect=drifted_asset):
            with self.assertRaisesRegex(
                ValueError,
                "workspace_entry.capability_contract_count must match the frozen workspace asset",
            ):
                hala_ode_validate_workspace_entry(entry)

    def test_filtered_capability_contract_helpers_match_frozen_boundary(self) -> None:
        entry = hala_ode_workspace_entry()
        public_contracts = hala_ode_public_capability_contracts()
        internal_contracts = hala_ode_internal_validation_capability_contracts()

        self.assertIs(
            hala_ode.hala_ode_public_capability_contracts,
            hala_ode_public_capability_contracts,
        )
        self.assertIs(
            hala_ode.hala_ode_internal_validation_capability_contracts,
            hala_ode_internal_validation_capability_contracts,
        )
        self.assertEqual(
            tuple(contract.capability_id for contract in public_contracts),
            entry.public_capabilities,
        )
        self.assertEqual(
            tuple(contract.capability_id for contract in internal_contracts),
            entry.internal_validation_only_capabilities,
        )
        self.assertTrue(
            all(
                contract.commitment == OdeCommitmentLevel.PUBLIC_MAINLINE
                for contract in public_contracts
            )
        )
        self.assertTrue(
            all(
                contract.commitment == OdeCommitmentLevel.INTERNAL_VALIDATION
                for contract in internal_contracts
            )
        )
        self.assertEqual(
            len(public_contracts) + len(internal_contracts),
            entry.capability_contract_count,
        )

    def test_workspace_entry_binds_frozen_backflow_contract_asset(self) -> None:
        entry = hala_ode_workspace_entry()
        contract = hala_ode_foundation_backflow_contract()
        workspace_asset = hala_ode_asset("workspace_entry")
        contract_asset = hala_ode_asset("foundation_backflow_contract")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            entry.foundation_backflow_contract_asset,
            "documentation/foundation_backflow_contract.json",
        )
        self.assertEqual(
            workspace_asset["foundation_backflow_contract_asset"],
            entry.foundation_backflow_contract_asset,
        )
        self.assertEqual(contract_asset["asset_path"], contract.asset_path)
        self.assertEqual(contract.asset_path, entry.foundation_backflow_contract_asset)

    def test_workspace_entry_rejects_mismatched_backflow_contract_asset_reference(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "foundation_backflow_contract_asset must equal the frozen asset reference "
            "documentation/foundation_backflow_contract.json",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    foundation_backflow_contract_asset="foundation_packet.json",
                )
            )

    def test_workspace_entry_rejects_mismatched_backflow_contract_asset_path_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_contract = replace(
            hala_ode_foundation_backflow_contract(),
            asset_path="documentation/foundation_backflow_contract_drift.json",
        )

        with mock.patch.object(
            ode_foundation_module,
            "hala_ode_foundation_backflow_contract",
            return_value=drifted_contract,
        ):
            with self.assertRaisesRegex(
                ValueError,
                "foundation_backflow_contract.asset_path must equal the frozen asset path "
                "documentation/foundation_backflow_contract.json",
            ):
                hala_ode_validate_workspace_entry(
                    replace(
                        entry,
                        foundation_backflow_contract_asset=drifted_contract.asset_path,
                    )
                )

    def test_workspace_entry_rejects_backflow_contract_asset_packet_mismatch(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_packet = replace(
            entry.foundation_packet,
            backflow_contract_asset="documentation/foundation_backflow_contract_drift.json",
        )

        with self.assertRaisesRegex(
            ValueError,
            "workspace_entry foundation_backflow_contract_asset must match the foundation packet",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    foundation_packet=drifted_packet,
                )
            )

    def test_workspace_entry_binds_frozen_foundation_frozen_cpu_baseline_asset(self) -> None:
        entry = hala_ode_workspace_entry()
        baseline = hala_ode_foundation_frozen_cpu_baseline()
        workspace_asset = hala_ode_asset("workspace_entry")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            entry.foundation_frozen_cpu_baseline_asset,
            "performance_profiles/foundation_frozen_cpu_baseline.json",
        )
        self.assertEqual(
            workspace_asset["foundation_frozen_cpu_baseline_asset"],
            entry.foundation_frozen_cpu_baseline_asset,
        )
        self.assertEqual(
            baseline.asset_path,
            "performance_profiles/foundation_frozen_cpu_baseline",
        )

    def test_workspace_entry_rejects_mismatched_frozen_cpu_baseline_asset_reference(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "foundation_frozen_cpu_baseline_asset must equal the frozen asset reference "
            "performance_profiles/foundation_frozen_cpu_baseline.json",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    foundation_frozen_cpu_baseline_asset="foundation_packet.json",
                )
            )

    def test_workspace_entry_binds_frozen_hardware_promotion_evaluation_asset(self) -> None:
        entry = hala_ode_workspace_entry()
        evaluation = hala_ode_hardware_promotion_evaluation()
        workspace_asset = hala_ode_asset("workspace_entry")

        self.assertIs(hala_ode_validate_workspace_entry(entry), entry)
        self.assertEqual(
            entry.hardware_promotion_evaluation_asset,
            "performance_profiles/hardware_promotion_evaluation.json",
        )
        self.assertEqual(
            workspace_asset["hardware_promotion_evaluation_asset"],
            entry.hardware_promotion_evaluation_asset,
        )
        self.assertEqual(
            evaluation.asset_path,
            "performance_profiles/hardware_promotion_evaluation",
        )

    def test_workspace_entry_rejects_mismatched_hardware_promotion_asset_reference(self) -> None:
        entry = hala_ode_workspace_entry()

        with self.assertRaisesRegex(
            ValueError,
            "hardware_promotion_evaluation_asset must equal the frozen asset reference "
            "performance_profiles/hardware_promotion_evaluation.json",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    hardware_promotion_evaluation_asset="foundation_packet.json",
                )
            )

    def test_workspace_entry_rejects_mismatched_hardware_promotion_asset_path_binding(self) -> None:
        entry = hala_ode_workspace_entry()
        drifted_evaluation = replace(
            hala_ode_hardware_promotion_evaluation(),
            asset_path="performance_profiles/hardware_promotion_evaluation_drift",
        )

        with self.assertRaisesRegex(
            ValueError,
            "evaluation.asset_path must equal the frozen asset path "
            "performance_profiles/hardware_promotion_evaluation",
        ):
            hala_ode_validate_workspace_entry(
                replace(
                    entry,
                    hardware_promotion_evaluation=drifted_evaluation,
                    hardware_promotion_evaluation_asset=(
                        f"{drifted_evaluation.asset_path}.json"
                    ),
                )
            )

    def test_time_advance_event_cache_pack_binds_event_audit_records(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        report = hala_ode.hala_ode_build_event_audit_report(
            sample.system_definition,
            sample.step_trace,
            (event,),
        )
        pack = hala_ode.hala_ode_time_advance_event_cache_pack(
            sample.initial_values,
            sample.step_trace,
            report,
        )

        self.assertEqual(pack.pack_id, "time_advance_event_cache_pack")
        self.assertEqual(pack.asset_path, "time_advance_event_cache_pack")
        self.assertEqual(
            pack.contained_assets,
            (
                "time_advance_event_cache_pack/initial_value_specification",
                "time_advance_event_cache_pack/step_trace_record",
                "time_advance_event_cache_pack/event_audit_report",
            ),
        )
        self.assertEqual(pack.integration_targets, hala_ode_workspace_entry().integration_targets)
        self.assertEqual(pack.event_audit_report.event_count, sample.step_trace.event_hits)
        self.assertEqual(pack.event_audit_report.root_location_records[0].rule_name, "temperature_trip")
        self.assertEqual(pack.event_audit_report.jump_state_packs[0].t_event, 2.7)

    def test_event_cache_records_reject_frozen_binding_drift(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        report = hala_ode.hala_ode_build_event_audit_report(
            sample.system_definition,
            sample.step_trace,
            (event,),
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_object.workspace_entry must equal the frozen workspace entry "
            "hala.workspace.ode_ivp",
        ):
            hala_ode.hala_ode_validate_event_object(
                replace(event, workspace_entry="hala.workspace.ode_ivp.drift"),
                system_definition=sample.system_definition,
            )

        with self.assertRaisesRegex(
            ValueError,
            "root_location.asset_path must equal the frozen asset path "
            "time_advance_event_cache_pack/root_location_record",
        ):
            hala_ode.hala_ode_validate_root_location_record(
                replace(
                    report.root_location_records[0],
                    asset_path="time_advance_event_cache_pack/root_location_record_drift",
                ),
                system_definition=sample.system_definition,
            )

        with self.assertRaisesRegex(
            ValueError,
            "jump_state_pack.project_entry must equal the frozen project entry "
            "hala.project.ode_ivp",
        ):
            hala_ode.hala_ode_validate_jump_state_pack(
                replace(
                    report.jump_state_packs[0],
                    project_entry="hala.project.ode_ivp.drift",
                ),
                system_definition=sample.system_definition,
            )

    def test_event_audit_report_rejects_frozen_binding_drift(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        report = hala_ode.hala_ode_build_event_audit_report(
            sample.system_definition,
            sample.step_trace,
            (event,),
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_audit_report.asset_path must equal the frozen asset path "
            "time_advance_event_cache_pack/event_audit_report",
        ):
            hala_ode.hala_ode_validate_event_audit_report(
                replace(
                    report,
                    asset_path="time_advance_event_cache_pack/event_audit_report_drift",
                ),
                system_definition=sample.system_definition,
                step_trace=sample.step_trace,
            )

    def test_event_audit_report_rejects_internal_record_drift_without_system_context(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        report = hala_ode.hala_ode_build_event_audit_report(
            sample.system_definition,
            sample.step_trace,
            (event,),
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_objects must match event_audit_report.system_id",
        ):
            hala_ode.hala_ode_validate_event_audit_report(
                replace(
                    report,
                    event_objects=(
                        replace(
                            report.event_objects[0],
                            system_id="industrial.operating_condition_regression_pack.drift",
                        ),
                    ),
                )
            )

        with self.assertRaisesRegex(
            ValueError,
            "root_location_records must preserve event_object direction",
        ):
            hala_ode.hala_ode_validate_event_audit_report(
                replace(
                    report,
                    root_location_records=(
                        replace(
                            report.root_location_records[0],
                            direction="negative",
                        ),
                    ),
                )
            )

        with self.assertRaisesRegex(
            ValueError,
            "jump_state_packs must preserve root_location_records bracket times",
        ):
            hala_ode.hala_ode_validate_event_audit_report(
                replace(
                    report,
                    jump_state_packs=(
                        replace(
                            report.jump_state_packs[0],
                            pre_event_time=report.jump_state_packs[0].pre_event_time + 0.1,
                        ),
                    ),
                )
            )

        with self.assertRaisesRegex(
            ValueError,
            "jump_state_packs must preserve event_object.state_snapshot",
        ):
            hala_ode.hala_ode_validate_event_audit_report(
                replace(
                    report,
                    jump_state_packs=(
                        replace(
                            report.jump_state_packs[0],
                            event_state=(0.0, 0.0, 0.0),
                        ),
                    ),
                )
            )

    def test_event_records_reject_event_rule_contract_drift(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_object.terminal must match frozen event_rule_contracts",
        ):
            hala_ode.hala_ode_validate_event_object(
                replace(event, terminal=False),
                system_definition=sample.system_definition,
            )

        with self.assertRaisesRegex(
            ValueError,
            "event_object.source_tag must match frozen event_rule_contracts",
        ):
            hala_ode.hala_ode_validate_event_object(
                replace(event, source_tag="drifted_source"),
                system_definition=sample.system_definition,
            )

        with self.assertRaisesRegex(
            ValueError,
            "event_object.direction must satisfy frozen event_rule_contracts",
        ):
            hala_ode.hala_ode_validate_event_object(
                replace(event, direction="falling"),
                system_definition=sample.system_definition,
            )

        disabled_system = hala_ode.hala_ode_system_definition(
            "industrial.evented.disabled_trip",
            "explicit_ode",
            3,
            event_rule_names=("temperature_trip",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "temperature_trip",
                    "rising",
                    True,
                    False,
                    "industrial_regression_pack",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        with self.assertRaisesRegex(
            ValueError,
            "event_object must not record disabled event_rule_contracts",
        ):
            hala_ode.hala_ode_validate_event_object(
                replace(event, system_id=disabled_system.system_id),
                system_definition=disabled_system,
            )

    def test_runtime_bundle_rejects_time_advance_event_contract_drift(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        report = hala_ode.hala_ode_build_event_audit_report(
            sample.system_definition,
            sample.step_trace,
            (event,),
        )
        dynamics_pack = hala_ode.hala_ode_dynamics_result_object_pack(
            sample.system_definition,
            sample.result_archive,
        )
        time_pack = hala_ode.hala_ode_time_advance_event_cache_pack(
            sample.initial_values,
            sample.step_trace,
            report,
        )

        drifted_report = replace(
            report,
            event_objects=(replace(report.event_objects[0], terminal=False),),
        )
        drifted_bundle = hala_ode.OdeRuntimeWorkspaceBundle(
            dynamics_result_object_pack=dynamics_pack,
            time_advance_event_cache_pack=replace(
                time_pack,
                event_audit_report=drifted_report,
            ),
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_object.terminal must match frozen event_rule_contracts",
        ):
            hala_ode.hala_ode_validate_runtime_workspace_bundle(drifted_bundle)

    def test_event_audit_report_interpolates_jump_state_brackets(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.event_bracket_interpolation",
            "explicit_ode",
            1,
            event_rule_names=("crossing",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "crossing",
                    "rising",
                    True,
                    True,
                    "unit_test",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        step_trace = hala_ode.hala_ode_step_trace_record(
            system_definition.system_id,
            "dopri5",
            {
                "t": (0.0, 1.0, 2.0),
                "y": ((0.0,), (1.0,), (2.0,)),
            },
            accepted_steps=2,
            rejected_steps=0,
            event_hits=1,
            n_vars=1,
            initial_state=(0.0,),
        )
        event = {
            "rule_name": "crossing",
            "event_index": 0,
            "t_event": 0.75,
            "state_snapshot": (0.75,),
            "direction": "rising",
            "terminal": True,
            "source_tag": "unit_test",
            "bracket_start_time": 0.5,
            "bracket_end_time": 1.5,
            "location_method": "brent_root",
        }

        report = hala_ode.hala_ode_build_event_audit_report(
            system_definition,
            step_trace,
            (event,),
        )

        self.assertEqual(report.root_location_records[0].bracket_start_time, 0.5)
        self.assertEqual(report.root_location_records[0].bracket_end_time, 1.5)
        self.assertEqual(report.jump_state_packs[0].pre_event_time, 0.5)
        self.assertEqual(report.jump_state_packs[0].post_event_time, 1.5)
        self.assertEqual(report.jump_state_packs[0].pre_event_state, (0.5,))
        self.assertEqual(report.jump_state_packs[0].event_state, (0.75,))
        self.assertEqual(report.jump_state_packs[0].post_event_state, (1.5,))

    def test_time_advance_event_cache_pack_from_solution_rejects_missing_event_records(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }

        with self.assertRaisesRegex(
            ValueError,
            "event_count must match step_trace.event_hits",
        ):
            hala_ode.hala_ode_time_advance_event_cache_pack_from_solution(
                sample.system_definition,
                sample.initial_values,
                sample.step_trace.solver_name,
                solution,
                event_hits=sample.step_trace.event_hits,
            )

    def test_result_archive_from_solution_preserves_explicit_error_control_profile(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        if sample is None:
            self.fail("teaching sample should stay registered")

        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }
        archive = hala_ode.hala_ode_result_archive_from_solution(
            sample.system_definition,
            sample.initial_values,
            sample.step_trace.solver_name,
            solution,
            rejected_steps=sample.step_trace.rejected_steps,
            event_hits=sample.step_trace.event_hits,
            error_control_profile=sample.step_trace.error_control_profile,
            status=sample.result_archive.status,
            message=sample.result_archive.message,
        )

        self.assertEqual(
            archive.step_trace.error_control_profile,
            sample.step_trace.error_control_profile,
        )
        self.assertEqual(archive.step_trace.accepted_steps, sample.step_trace.accepted_steps)

    def test_result_archive_from_solution_preserves_extended_integration_targets(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        if sample is None:
            self.fail("teaching sample should stay registered")

        extended_targets = sample.system_definition.integration_targets + ("custom.audit.export",)
        system_definition = replace(sample.system_definition, integration_targets=extended_targets)
        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }
        archive = hala_ode.hala_ode_result_archive_from_solution(
            system_definition,
            sample.initial_values,
            sample.step_trace.solver_name,
            solution,
            rejected_steps=sample.step_trace.rejected_steps,
            event_hits=sample.step_trace.event_hits,
            error_control_profile=sample.step_trace.error_control_profile,
            status=sample.result_archive.status,
            message=sample.result_archive.message,
        )

        self.assertEqual(archive.system_definition.integration_targets, extended_targets)
        self.assertEqual(archive.workspace_targets, extended_targets)

    def test_validate_result_archive_rejects_workspace_target_drift(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        if sample is None:
            self.fail("teaching sample should stay registered")

        extended_targets = sample.system_definition.integration_targets + ("custom.audit.export",)
        system_definition = replace(sample.system_definition, integration_targets=extended_targets)
        archive = replace(
            sample.result_archive,
            system_definition=system_definition,
            workspace_targets=sample.result_archive.workspace_targets,
        )

        with self.assertRaisesRegex(
            ValueError,
            "result_archive.workspace_targets must match "
            "result_archive.system_definition.integration_targets",
        ):
            hala_ode.hala_ode_validate_result_archive(archive)

    def test_dynamics_result_object_pack_from_solution_wraps_formal_archive(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        if sample is None:
            self.fail("teaching sample should stay registered")

        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }
        pack = hala_ode.hala_ode_dynamics_result_object_pack_from_solution(
            sample.system_definition,
            sample.initial_values,
            sample.step_trace.solver_name,
            solution,
            rejected_steps=sample.step_trace.rejected_steps,
            event_hits=sample.step_trace.event_hits,
            error_control_profile=sample.step_trace.error_control_profile,
            status=sample.result_archive.status,
            message=sample.result_archive.message,
        )

        self.assertEqual(pack.pack_id, "dynamics_result_object_pack")
        self.assertEqual(pack.asset_path, "dynamics_result_object_pack")
        self.assertEqual(
            pack.contained_assets,
            (
                "dynamics_result_object_pack/system_definition_object",
                "dynamics_result_object_pack/result_archive",
            ),
        )
        self.assertEqual(pack.integration_targets, sample.system_definition.integration_targets)
        self.assertEqual(pack.result_archive.system_definition, sample.system_definition)
        self.assertEqual(pack.result_archive.initial_values, sample.initial_values)
        self.assertEqual(
            pack.result_archive.step_trace.error_control_profile,
            sample.step_trace.error_control_profile,
        )

    def test_workspace_records_from_solution_preserve_profile_and_event_payload(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find(
            "industrial_operating_condition_regression_pack"
        )
        if sample is None:
            self.fail("industrial regression sample should stay registered")

        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }
        event = hala_ode.hala_ode_event_object(
            sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            (0.69, 344.0, 0.81),
            "positive",
            True,
            source_tag="industrial_regression_pack",
        )
        records = hala_ode.hala_ode_workspace_records_from_solution(
            sample.system_definition,
            sample.initial_values,
            sample.step_trace.solver_name,
            solution,
            rejected_steps=sample.step_trace.rejected_steps,
            event_hits=sample.step_trace.event_hits,
            error_control_profile=sample.step_trace.error_control_profile,
            events=(event,),
            status=sample.result_archive.status,
            message=sample.result_archive.message,
            diagnostics=sample.diagnostics,
        )

        self.assertEqual(
            tuple(record["asset_path"] for record in records),
            (
                "dynamics_result_object_pack",
                "time_advance_event_cache_pack",
                "dynamics_result_object_pack/system_definition_object",
                "time_advance_event_cache_pack/initial_value_specification",
                "time_advance_event_cache_pack/step_trace_record",
                "time_advance_event_cache_pack/event_audit_report",
                "dynamics_result_object_pack/result_archive",
            ),
        )
        self.assertEqual(
            records[4]["error_control_profile"]["solver_name"],
            sample.step_trace.error_control_profile.solver_name,
        )
        self.assertEqual(records[5]["event_count"], sample.step_trace.event_hits)
        self.assertEqual(records[5]["event_objects"][0]["rule_name"], "temperature_trip")
        self.assertEqual(
            records[6]["step_trace"]["error_control_profile"]["solver_name"],
            sample.step_trace.error_control_profile.solver_name,
        )
        self.assertEqual(records[6]["status"], sample.result_archive.status)

    def test_time_advance_event_cache_pack_from_solution_preserves_extended_integration_targets(self) -> None:
        sample = hala_ode.hala_ode_acceptance_sample_pack_find("ivp_teaching_sample")
        if sample is None:
            self.fail("teaching sample should stay registered")

        extended_targets = sample.system_definition.integration_targets + ("custom.audit.export",)
        system_definition = replace(sample.system_definition, integration_targets=extended_targets)
        solution = {
            "t": sample.step_trace.time_grid,
            "y": sample.step_trace.state_preview,
        }
        pack = hala_ode.hala_ode_time_advance_event_cache_pack_from_solution(
            system_definition,
            sample.initial_values,
            sample.step_trace.solver_name,
            solution,
            rejected_steps=sample.step_trace.rejected_steps,
            event_hits=sample.step_trace.event_hits,
            error_control_profile=sample.step_trace.error_control_profile,
        )

        self.assertEqual(pack.integration_targets, extended_targets)

    def test_formal_solve_result_builds_frozen_packs_and_workspace_records(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay",
            "explicit_ode",
            1,
            parameter_names=("decay",),
            parameter_bindings=(
                hala_ode.hala_ode_parameter_binding("decay", 1.0, "unit_test"),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            1.0,
            t_eval=(0.0, 0.25, 0.5, 0.75, 1.0),
            backend="python",
        )

        dynamics_pack = hala_ode.hala_ode_dynamics_result_object_pack_from_formal_result(result)
        time_pack = hala_ode.hala_ode_time_advance_event_cache_pack_from_formal_result(result)
        records = hala_ode.hala_ode_workspace_records_from_formal_result(result)

        self.assertTrue(result.success)
        self.assertEqual(dynamics_pack.pack_id, "dynamics_result_object_pack")
        self.assertEqual(time_pack.pack_id, "time_advance_event_cache_pack")
        self.assertEqual(
            dynamics_pack.integration_targets,
            hala_ode_workspace_entry().integration_targets,
        )
        self.assertEqual(time_pack.integration_targets, dynamics_pack.integration_targets)
        self.assertEqual(time_pack.event_audit_report.event_count, 0)
        self.assertEqual(
            tuple(record["asset_path"] for record in records),
            (
                "dynamics_result_object_pack",
                "time_advance_event_cache_pack",
                "dynamics_result_object_pack/system_definition_object",
                "time_advance_event_cache_pack/initial_value_specification",
                "time_advance_event_cache_pack/step_trace_record",
                "time_advance_event_cache_pack/event_audit_report",
                "dynamics_result_object_pack/result_archive",
            ),
        )
        self.assertEqual(records[0]["result_archive"]["status"], result.status)
        self.assertEqual(records[1]["event_audit_report"]["event_count"], result.n_events_found)
        self.assertEqual(records[-1]["workspace_targets"], list(dynamics_pack.integration_targets))
        self.assertEqual(result.dynamics_result_object_pack, dynamics_pack)
        self.assertEqual(result.time_advance_event_cache_pack, time_pack)
        self.assertEqual(result.workspace_records, records)

        payload = result.to_dict()
        self.assertEqual(payload["dynamics_result_object_pack"]["pack_id"], dynamics_pack.pack_id)
        self.assertEqual(
            payload["time_advance_event_cache_pack"]["pack_id"],
            time_pack.pack_id,
        )
        self.assertEqual(
            tuple(record["asset_path"] for record in payload["workspace_records"]),
            tuple(record["asset_path"] for record in records),
        )

    def test_formal_solve_result_exports_event_root_metadata(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_event_metadata",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "hit_half",
                    direction="falling",
                    terminal=True,
                    enabled=True,
                    source_tag="unit_test",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            1.5,
            t_eval=(0.0, 0.25, 0.5, 0.75, 1.0),
            event_functions={"hit_half": lambda _time, state: state[0] - 0.5},
            backend="python",
        )

        event_payload = result.to_dict()["events"][0]
        root_record = result.event_audit_report.root_location_records[0]

        self.assertEqual(result.status, "event_terminal")
        self.assertEqual(event_payload["rule_name"], "hit_half")
        self.assertLess(event_payload["bracket_start_time"], event_payload["t_event"])
        self.assertGreater(event_payload["bracket_end_time"], event_payload["t_event"])
        self.assertEqual(event_payload["location_method"], "brent_root")
        self.assertEqual(event_payload["bracket_start_time"], root_record.bracket_start_time)
        self.assertEqual(event_payload["bracket_end_time"], root_record.bracket_end_time)
        self.assertEqual(event_payload["location_method"], root_record.location_method)

    def test_formal_result_workspace_bundle_tracks_pack_and_record_views(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_bundle",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state, _parameters: (-state[0],),
            1.0,
            t_eval=(0.0, 0.25, 0.5, 0.75, 1.0),
            backend="python",
        )

        bundle = hala_ode.hala_ode_workspace_bundle_from_formal_result(result)

        self.assertIs(hala_ode.hala_ode_validate_runtime_workspace_bundle(bundle), bundle)
        self.assertEqual(bundle.bundle_id, "ode_ivp_runtime_workspace_bundle")
        self.assertEqual(
            bundle.asset_path,
            "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle",
        )
        self.assertEqual(bundle.dynamics_result_object_pack, result.dynamics_result_object_pack)
        self.assertEqual(bundle.time_advance_event_cache_pack, result.time_advance_event_cache_pack)
        self.assertEqual(bundle.workspace_records, result.workspace_records)
        self.assertEqual(result.workspace_bundle, bundle)

        payload = result.to_dict()["workspace_bundle"]
        self.assertEqual(payload["bundle_id"], bundle.bundle_id)
        self.assertEqual(payload["asset_path"], bundle.asset_path)
        self.assertEqual(
            payload["dynamics_result_object_pack"]["pack_id"],
            bundle.dynamics_result_object_pack.pack_id,
        )
        self.assertEqual(
            tuple(record["asset_path"] for record in payload["workspace_records"]),
            tuple(record["asset_path"] for record in bundle.workspace_records),
        )

    def test_formal_solve_rejects_parameter_lookup_outside_frozen_parameter_scope(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_missing_parameter_freeze",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "without frozen parameter_bindings",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state, parameters: (-parameters["decay"] * state[0],),
                1.0,
                t_eval=(0.0, 0.25, 0.5, 0.75, 1.0),
                backend="python",
            )

    def test_runtime_workspace_bundle_rejects_asset_path_drift(self) -> None:
        bundle = hala_ode.hala_ode_workspace_bundle_from_formal_result(
            hala_ode.hala_ode_solve_formal_ivp(
                hala_ode.hala_ode_system_definition(
                    "teaching.scalar_decay_bundle_asset_path_drift",
                    "explicit_ode",
                    1,
                    integration_targets=hala_ode_workspace_entry().integration_targets,
                ),
                hala_ode.hala_ode_initial_value_specification(
                    "teaching.scalar_decay_bundle_asset_path_drift",
                    0.0,
                    ("y",),
                    (1.0,),
                    "unit_test",
                    True,
                ),
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                backend="python",
            )
        )

        with self.assertRaisesRegex(
            ValueError,
            "runtime_workspace_bundle.asset_path must equal the frozen asset path "
            "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle",
        ):
            hala_ode.hala_ode_validate_runtime_workspace_bundle(
                replace(
                    bundle,
                    asset_path="desktop_shell.workspace/ode_ivp_runtime_workspace_bundle_drift",
                )
            )

    def test_runtime_workspace_bundle_rejects_result_archive_step_trace_drift(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_bundle_drift",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        bundle = result.workspace_bundle
        drifted_bundle = replace(
            bundle,
            dynamics_result_object_pack=replace(
                bundle.dynamics_result_object_pack,
                result_archive=replace(
                    bundle.result_archive,
                    step_trace=replace(
                        bundle.step_trace,
                        accepted_steps=bundle.step_trace.accepted_steps + 1,
                    ),
                ),
            ),
        )

        with self.assertRaisesRegex(
            ValueError,
            "runtime_workspace_bundle.step_trace must match "
            "dynamics_result_object_pack.result_archive.step_trace",
        ):
            hala_ode.hala_ode_validate_runtime_workspace_bundle(drifted_bundle)

    def test_archive_workspace_records_writes_frozen_asset_files(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_workspace_archive",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_ode.hala_ode_archive_workspace_records(tmpdir, result.workspace_records)

            self.assertIn("dynamics_result_object_pack.json", written)
            self.assertIn("time_advance_event_cache_pack.json", written)
            self.assertIn("dynamics_result_object_pack/result_archive.json", written)

            result_archive = json.loads(
                Path(written["dynamics_result_object_pack/result_archive.json"]).read_text(
                    encoding="utf-8"
                )
            )
            step_trace = json.loads(
                Path(
                    written["time_advance_event_cache_pack/step_trace_record.json"]
                ).read_text(encoding="utf-8")
            )
            self.assertEqual(result_archive["status"], result.status)
            self.assertEqual(step_trace["asset_path"], result.step_trace.asset_path)

    def test_archive_workspace_records_rejects_path_escape(self) -> None:
        record = dict(hala_ode.hala_ode_builtin_workspace_records()[0])
        record["asset_path"] = "../escape"

        with tempfile.TemporaryDirectory() as tmpdir:
            with self.assertRaisesRegex(
                ValueError,
                "record asset_path must not contain '.', '..', or empty path segments",
            ):
                hala_ode.hala_ode_archive_workspace_records(tmpdir, (record,))

    def test_archive_formal_result_writes_runtime_workspace_records(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_archive",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_ode.hala_ode_archive_formal_result(tmpdir, result)

            self.assertEqual(
                set(written),
                {
                    "dynamics_result_object_pack.json",
                    "time_advance_event_cache_pack.json",
                    "dynamics_result_object_pack/system_definition_object.json",
                    "time_advance_event_cache_pack/initial_value_specification.json",
                    "time_advance_event_cache_pack/step_trace_record.json",
                    "time_advance_event_cache_pack/event_audit_report.json",
                    "dynamics_result_object_pack/result_archive.json",
                },
            )
            archived_result = json.loads(
                Path(written["dynamics_result_object_pack/result_archive.json"]).read_text(
                    encoding="utf-8"
                )
            )
            self.assertEqual(archived_result["status"], result.status)
            self.assertEqual(archived_result["asset_path"], result.result_archive.asset_path)

    def test_archive_formal_result_rebuilds_canonical_records_instead_of_trusting_workspace_records(
        self,
    ) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_archive_rebuild",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        drifted_records = [dict(record) for record in result.workspace_records]
        drifted_records[-1]["status"] = "drifted_status"
        drifted_records[4]["accepted_steps"] = result.step_trace.accepted_steps + 7

        class DriftedFormalResult:
            def __init__(self, canonical_result: hala_ode.OdeFormalSolveResult) -> None:
                self.system_definition = canonical_result.system_definition
                self.initial_values = canonical_result.initial_values
                self.step_trace = canonical_result.step_trace
                self.event_audit_report = canonical_result.event_audit_report
                self.result_archive = canonical_result.result_archive
                self.workspace_records = tuple(drifted_records)

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_ode.hala_ode_archive_formal_result(
                tmpdir, DriftedFormalResult(result)
            )

            archived_result = json.loads(
                Path(written["dynamics_result_object_pack/result_archive.json"]).read_text(
                    encoding="utf-8"
                )
            )
            archived_step_trace = json.loads(
                Path(
                    written["time_advance_event_cache_pack/step_trace_record.json"]
                ).read_text(encoding="utf-8")
            )

            self.assertEqual(archived_result["status"], result.status)
            self.assertNotEqual(archived_result["status"], "drifted_status")
            self.assertEqual(
                archived_step_trace["accepted_steps"], result.step_trace.accepted_steps
            )
            self.assertNotEqual(
                archived_step_trace["accepted_steps"], drifted_records[4]["accepted_steps"]
            )

    def test_archive_formal_result_accepts_runtime_workspace_bundle(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_bundle_archive",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_ode.hala_ode_archive_formal_result(tmpdir, result.workspace_bundle)

            self.assertEqual(
                set(written),
                {
                    "dynamics_result_object_pack.json",
                    "time_advance_event_cache_pack.json",
                    "dynamics_result_object_pack/system_definition_object.json",
                    "time_advance_event_cache_pack/initial_value_specification.json",
                    "time_advance_event_cache_pack/step_trace_record.json",
                    "time_advance_event_cache_pack/event_audit_report.json",
                    "dynamics_result_object_pack/result_archive.json",
                },
            )

    def test_archive_runtime_workspace_bundle_uses_runtime_bundle_asset_path(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_bundle_archive",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            written = hala_ode.hala_ode_archive_runtime_workspace_bundle(
                tmpdir, result.workspace_bundle
            )

            self.assertEqual(
                Path(written).relative_to(Path(tmpdir)).as_posix(),
                "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle.json",
            )
            runtime_bundle = json.loads(Path(written).read_text(encoding="utf-8"))
            self.assertEqual(runtime_bundle["bundle_id"], result.workspace_bundle.bundle_id)
            self.assertEqual(runtime_bundle["asset_path"], result.workspace_bundle.asset_path)
            self.assertEqual(
                runtime_bundle["workspace_records"][0]["asset_path"],
                result.workspace_bundle.workspace_records[0]["asset_path"],
            )

    def test_archive_workspace_package_writes_frozen_assets_and_runtime_records(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_workspace_package",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)

            self.assertEqual(
                set(archived),
                {"foundation_assets", "workspace_records", "runtime_workspace_bundle"},
            )
            self.assertIn("workspace_entry", archived["foundation_assets"])
            self.assertIn("workspace_bundle", archived["foundation_assets"])
            self.assertIn("acceptance_report", archived["foundation_assets"])
            self.assertIn(
                "dynamics_result_object_pack/result_archive.json",
                archived["workspace_records"],
            )
            self.assertIn(
                "time_advance_event_cache_pack/step_trace_record.json",
                archived["workspace_records"],
            )

            workspace_entry_asset = json.loads(
                Path(archived["foundation_assets"]["workspace_entry"]).read_text(
                    encoding="utf-8"
                )
            )
            result_archive = json.loads(
                Path(
                    archived["workspace_records"]["dynamics_result_object_pack/result_archive.json"]
                ).read_text(encoding="utf-8")
            )
            runtime_bundle = json.loads(
                Path(archived["runtime_workspace_bundle"]).read_text(encoding="utf-8")
            )
            self.assertEqual(
                Path(archived["runtime_workspace_bundle"])
                .relative_to(Path(tmpdir))
                .as_posix(),
                "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle.json",
            )
            self.assertEqual(
                workspace_entry_asset["workspace_entry"],
                hala_ode_workspace_entry().workspace_entry,
            )
            self.assertEqual(result_archive["status"], result.status)
            self.assertEqual(result_archive["asset_path"], result.result_archive.asset_path)
            self.assertEqual(runtime_bundle["bundle_id"], result.workspace_bundle.bundle_id)
            self.assertEqual(runtime_bundle["asset_path"], result.workspace_bundle.asset_path)
            self.assertEqual(
                runtime_bundle["workspace_records"][0]["asset_path"],
                result.workspace_bundle.workspace_records[0]["asset_path"],
            )

    def test_archive_workspace_package_accepts_runtime_workspace_bundle(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_workspace_package",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(
                tmpdir, result.workspace_bundle
            )

            self.assertIn("foundation_packet", archived["foundation_assets"])
            self.assertIn(
                "time_advance_event_cache_pack/event_audit_report.json",
                archived["workspace_records"],
            )
            runtime_bundle = json.loads(
                Path(archived["runtime_workspace_bundle"]).read_text(encoding="utf-8")
            )
            self.assertEqual(
                runtime_bundle["bundle_id"], result.workspace_bundle.bundle_id
            )

    def test_validate_archived_workspace_package_accepts_canonical_archive(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_archive_validate",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            hala_ode.hala_ode_archive_workspace_package(tmpdir, result)
            report = hala_ode.hala_ode_validate_archived_workspace_package(tmpdir)

            self.assertTrue(report.valid)
            self.assertEqual(report.validation_id, "archived_workspace_package.ode_ivp")
            self.assertIn(
                "HALA_ODE_ARCHIVE_VALIDATED",
                {item.code for item in report.diagnostics},
            )

    def test_validate_archived_workspace_package_detects_runtime_bundle_drift(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_archive_bundle_drift",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)
            runtime_bundle_path = Path(archived["runtime_workspace_bundle"])
            runtime_bundle = json.loads(runtime_bundle_path.read_text(encoding="utf-8"))
            runtime_bundle["asset_path"] = "desktop_shell.workspace/ode_ivp_runtime_bundle_drift"
            runtime_bundle_path.write_text(
                json.dumps(runtime_bundle, indent=2),
                encoding="utf-8",
            )

            report = hala_ode.hala_ode_validate_archived_workspace_package(tmpdir)

            self.assertFalse(report.valid)
            self.assertIn(
                "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
                {item.code for item in report.diagnostics},
            )

    def test_validate_archived_workspace_package_detects_foundation_and_record_drift(
        self,
    ) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_archive_record_drift",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)

            workspace_entry_path = Path(archived["foundation_assets"]["workspace_entry"])
            workspace_entry_payload = json.loads(
                workspace_entry_path.read_text(encoding="utf-8")
            )
            workspace_entry_payload["workspace_entry"] = "hala.workspace.ode_ivp_drift"
            workspace_entry_path.write_text(
                json.dumps(workspace_entry_payload, indent=2),
                encoding="utf-8",
            )

            result_archive_path = Path(
                archived["workspace_records"]["dynamics_result_object_pack/result_archive.json"]
            )
            result_archive_payload = json.loads(
                result_archive_path.read_text(encoding="utf-8")
            )
            result_archive_payload["status"] = "drifted_status"
            result_archive_path.write_text(
                json.dumps(result_archive_payload, indent=2),
                encoding="utf-8",
            )

            report = hala_ode.hala_ode_validate_archived_workspace_package(tmpdir)
            codes = {item.code for item in report.diagnostics}

            self.assertFalse(report.valid)
            self.assertIn("HALA_ODE_ARCHIVE_FOUNDATION_ASSET_CONTENT_MISMATCH", codes)
            self.assertIn("HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH", codes)

    def test_load_archived_runtime_workspace_bundle_round_trips_minimal_formal_archive(
        self,
    ) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_bundle_load",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            hala_ode.hala_ode_archive_formal_result(tmpdir, result)
            hala_ode.hala_ode_archive_runtime_workspace_bundle(tmpdir, result)

            loaded = hala_ode.hala_ode_load_archived_runtime_workspace_bundle(tmpdir)

            self.assertIsInstance(loaded, hala_ode.OdeRuntimeWorkspaceBundle)
            self.assertEqual(loaded.to_dict(), result.workspace_bundle.to_dict())
            self.assertEqual(loaded.records, result.workspace_bundle.records)

    def test_load_archived_formal_result_builds_archived_formal_result_view(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_formal_result_load",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            hala_ode.hala_ode_archive_workspace_package(tmpdir, result)

            loaded = hala_ode.hala_ode_load_archived_formal_result(tmpdir)

            self.assertIsInstance(loaded, hala_ode.OdeArchivedFormalResult)
            self.assertIsInstance(loaded.workspace_bundle, hala_ode.OdeRuntimeWorkspaceBundle)
            self.assertEqual(loaded.archive_root, Path(tmpdir))
            self.assertIsNotNone(loaded.validation_report)
            assert loaded.validation_report is not None
            self.assertTrue(loaded.validation_report.valid)
            self.assertIn(
                "HALA_ODE_ARCHIVE_VALIDATED",
                {item.code for item in loaded.validation_report.diagnostics},
            )
            self.assertEqual(loaded.workspace_bundle, result.workspace_bundle)
            self.assertEqual(loaded.result_archive, result.result_archive)
            self.assertEqual(loaded.system_definition, result.system_definition)
            self.assertEqual(loaded.initial_values, result.initial_values)
            self.assertEqual(loaded.step_trace, result.step_trace)
            self.assertEqual(loaded.event_audit_report, result.event_audit_report)
            self.assertEqual(loaded.solver_name, result.solver_name)
            self.assertEqual(loaded.status, result.status)
            self.assertEqual(loaded.message, result.message)
            self.assertEqual(loaded.success, result.success)
            self.assertEqual(loaded.n_events_found, result.n_events_found)
            self.assertEqual(loaded.diagnostics, result.result_archive.diagnostics)
            self.assertEqual(loaded.bundle_id, result.workspace_bundle.bundle_id)

            payload = loaded.to_dict()
            self.assertEqual(payload["archive_root"], tmpdir)
            self.assertIsNotNone(payload["validation_report"])
            self.assertTrue(payload["validation_report"]["valid"])
            self.assertEqual(payload["workspace_bundle"], result.workspace_bundle.to_dict())
            self.assertEqual(payload["result_archive"], result.result_archive.to_dict())
            self.assertEqual(payload["diagnostics"], [item.to_dict() for item in result.diagnostics])

    def test_load_archived_formal_result_rejects_foundation_asset_drift(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_formal_result_load_foundation_drift",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)

            workspace_entry_path = Path(archived["foundation_assets"]["workspace_entry"])
            workspace_entry_payload = json.loads(
                workspace_entry_path.read_text(encoding="utf-8")
            )
            workspace_entry_payload["workspace_entry"] = "hala.workspace.ode_ivp_drift"
            workspace_entry_path.write_text(
                json.dumps(workspace_entry_payload, indent=2),
                encoding="utf-8",
            )

            with self.assertRaisesRegex(
                ValueError,
                "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_CONTENT_MISMATCH",
            ):
                hala_ode.hala_ode_load_archived_formal_result(tmpdir)

    def test_load_archived_runtime_workspace_bundle_rejects_runtime_record_drift(
        self,
    ) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_bundle_load_drift",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)
            archived_records = archived["workspace_records"]

            step_trace_path = Path(
                archived_records["time_advance_event_cache_pack/step_trace_record.json"]
            )
            step_trace_payload = json.loads(step_trace_path.read_text(encoding="utf-8"))
            step_trace_payload["accepted_steps"] = step_trace_payload["accepted_steps"] + 1
            step_trace_path.write_text(
                json.dumps(step_trace_payload, indent=2),
                encoding="utf-8",
            )

            with self.assertRaisesRegex(
                ValueError,
                "runtime workspace record content does not match",
            ):
                hala_ode.hala_ode_load_archived_runtime_workspace_bundle(tmpdir)

            with self.assertRaisesRegex(
                ValueError,
                "HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH",
            ):
                hala_ode.hala_ode_load_archived_formal_result(tmpdir)

    def test_load_archived_runtime_workspace_bundle_rejects_missing_frozen_binding(
        self,
    ) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_runtime_bundle_missing_frozen_binding",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )

        with tempfile.TemporaryDirectory() as tmpdir:
            archived = hala_ode.hala_ode_archive_workspace_package(tmpdir, result)
            runtime_bundle_path = Path(archived["runtime_workspace_bundle"])
            runtime_bundle = json.loads(runtime_bundle_path.read_text(encoding="utf-8"))

            system_record_asset = "dynamics_result_object_pack/system_definition_object"
            runtime_bundle["dynamics_result_object_pack"]["system_definition"].pop(
                "version_tag"
            )
            for record in runtime_bundle["workspace_records"]:
                if record["asset_path"] == system_record_asset:
                    record.pop("version_tag")
                    system_record_path = Path(
                        archived["workspace_records"][f"{system_record_asset}.json"]
                    )
                    system_record_path.write_text(
                        json.dumps(record, indent=2),
                        encoding="utf-8",
                    )
                    break
            runtime_bundle_path.write_text(
                json.dumps(runtime_bundle, indent=2),
                encoding="utf-8",
            )

            report = hala_ode.hala_ode_validate_archived_workspace_package(tmpdir)
            self.assertFalse(report.valid)
            self.assertIn(
                "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
                {item.code for item in report.diagnostics},
            )

            with self.assertRaisesRegex(
                ValueError,
                "system_definition.version_tag must be present",
            ):
                hala_ode.hala_ode_load_archived_runtime_workspace_bundle(tmpdir)

            with self.assertRaisesRegex(
                ValueError,
                "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
            ):
                hala_ode.hala_ode_load_archived_formal_result(tmpdir)

    def test_formal_solve_rejects_ad_hoc_event_functions_without_frozen_contracts(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_without_event_contracts",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_functions require formal event_rule_contracts on system_definition",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                event_functions={"hit_half": lambda _time, state: state[0] - 0.5},
                backend="python",
            )

    def test_formal_solve_rejects_event_names_without_frozen_contracts(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_missing_event_contract_freeze",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "formal system definitions with event_rule_names must freeze event_rule_contracts",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                backend="python",
            )

    def test_formal_solve_rejects_undeclared_event_rule_callbacks(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_undeclared_event_callback",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "hit_half",
                    direction="falling",
                    terminal=True,
                    enabled=True,
                    source_tag="unit_test",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "event_functions mapping must not declare undeclared formal event rules",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                event_functions={
                    "hit_half": lambda _time, state: state[0] - 0.5,
                    "extra_rule": lambda _time, state: state[0] - 0.25,
                },
                backend="python",
            )

    def test_formal_solve_rejects_callback_for_disabled_event_rule(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_disabled_event_callback",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "hit_half",
                    direction="falling",
                    terminal=True,
                    enabled=False,
                    source_tag="unit_test",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "disabled event rule 'hit_half' must not receive an event function",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                event_functions={"hit_half": lambda _time, state: state[0] - 0.5},
                backend="python",
            )

    def test_formal_solve_rejects_noncallable_enabled_event_rule(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_noncallable_event_callback",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "hit_half",
                    direction="falling",
                    terminal=True,
                    enabled=True,
                    source_tag="unit_test",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )

        with self.assertRaisesRegex(
            ValueError,
            "event function for rule 'hit_half' must be callable",
        ):
            hala_ode.hala_ode_solve_formal_ivp(
                system_definition,
                initial_values,
                lambda _time, state: (-state[0],),
                0.5,
                t_eval=(0.0, 0.25, 0.5),
                event_functions={"hit_half": 0},
                backend="python",
            )

    def test_native_formal_solve_preserves_frozen_event_contracts(self) -> None:
        if hala_ode._get_native_ode_formal_runtime_lib() is None:
            self.skipTest("native ODE runtime unavailable")

        system_definition = hala_ode.hala_ode_system_definition(
            "probe.native_evented_decay",
            "explicit_ode",
            1,
            event_rule_names=("hit_half",),
            event_rule_contracts=(
                hala_ode.hala_ode_event_rule_contract(
                    "hit_half",
                    direction="falling",
                    terminal=True,
                    enabled=True,
                    source_tag="native_probe",
                ),
            ),
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "native_probe",
            True,
        )

        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            3.0,
            t_eval=(0.0, 0.25, 0.5, 0.75, 1.0, 1.25),
            event_functions={"hit_half": lambda _time, state: state[0] - 0.5},
            backend="native",
        )

        self.assertTrue(result.native_backend_used)
        self.assertTrue(result.success)
        self.assertEqual(result.status, "event_terminal")
        self.assertEqual(result.n_events_found, 1)
        self.assertEqual(result.events[0].rule_name, "hit_half")
        self.assertEqual(result.events[0].event_index, 0)
        self.assertEqual(result.events[0].direction, "falling")
        self.assertTrue(result.events[0].terminal)
        self.assertEqual(result.events[0].source_tag, "native_probe")
        self.assertLess(
            abs(
                result.event_audit_report.root_location_records[0].located_time
                - math.log(2.0)
            ),
            1.0e-2,
        )
        self.assertEqual(
            result.event_audit_report.root_location_records[0].location_method,
            "brent_root",
        )
        self.assertLess(
            result.event_audit_report.root_location_records[0].bracket_start_time,
            result.event_audit_report.root_location_records[0].located_time,
        )
        self.assertGreater(
            result.event_audit_report.root_location_records[0].bracket_end_time,
            result.event_audit_report.root_location_records[0].located_time,
        )
        self.assertEqual(result.event_audit_report.jump_state_packs[0].rule_name, "hit_half")
        self.assertEqual(result.workspace_records[-1]["status"], "event_terminal")

    def test_formal_solve_workspace_records_reject_archive_drift(self) -> None:
        system_definition = hala_ode.hala_ode_system_definition(
            "teaching.scalar_decay_drift_check",
            "explicit_ode",
            1,
            integration_targets=hala_ode_workspace_entry().integration_targets,
        )
        initial_values = hala_ode.hala_ode_initial_value_specification(
            system_definition.system_id,
            0.0,
            ("y",),
            (1.0,),
            "unit_test",
            True,
        )
        result = hala_ode.hala_ode_solve_formal_ivp(
            system_definition,
            initial_values,
            lambda _time, state: (-state[0],),
            0.5,
            t_eval=(0.0, 0.25, 0.5),
            backend="python",
        )
        drifted_result = replace(
            result,
            result_archive=replace(
                result.result_archive,
                step_trace=replace(
                    result.step_trace,
                    accepted_steps=result.step_trace.accepted_steps + 1,
                ),
            ),
        )

        with self.assertRaisesRegex(
            ValueError,
            "formal_result.result_archive.step_trace must match formal_result.step_trace",
        ):
            hala_ode.hala_ode_workspace_records_from_formal_result(drifted_result)


if __name__ == "__main__":
    unittest.main()
