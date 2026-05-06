import json
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import hala.parallel as hala_parallel
import hala.parallel.scheduler_assets as scheduler_assets_module

from hala.parallel import (
    DEVICE_CAPABILITY_CATALOG_TEMPLATE,
    DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE,
    GPU_JOB_TICKET_TEMPLATE,
    OPERATOR_PROMOTION_LIST,
    SCHEDULER_ACCEPTANCE_GATES,
    SCHEDULER_ACCEPTANCE_SAMPLES,
    SCHEDULER_CAPABILITY_COMMITMENTS,
    SCHEDULER_COORDINATION_CONTRACTS,
    SCHEDULER_FOUNDATION_FREEZE_MANIFEST,
    SCHEDULER_FOUNDATION_PACKET,
    SCHEDULER_HARDWARE_EVALUATION_LANES,
    SCHEDULER_INTEGRATION_TARGETS,
    SCHEDULER_PENDING_PROMOTION_CAPABILITY_IDS,
    SCHEDULER_PHASE_PROGRESSION,
    SCHEDULER_REFERENCE_PROFILES,
    SCHEDULER_ROLE_TARGETS,
    SCHEDULER_SHARED_FOUNDATION_RECOVERY_POINTS,
    SCHEDULER_WORKFLOW_RUNTIME_SUMMARIES,
    SCHEDULER_WORKSPACE_ENTRY,
    SCHEDULER_WORKSPACE_ROUTES,
    THREAD_POOL_CONFIG_TEMPLATES,
    TASK_GRAPH_DEFINITION_SPEC,
    hala_parallel_scheduler_asset,
    hala_parallel_scheduler_acceptance_gates,
    hala_parallel_scheduler_acceptance_evidence,
    hala_parallel_scheduler_acceptance_samples,
    hala_parallel_scheduler_device_capability_catalog_template,
    hala_parallel_scheduler_device_topology_snapshot_template,
    hala_parallel_scheduler_capability_commitment,
    hala_parallel_scheduler_capability_commitments,
    hala_parallel_scheduler_coordination_contract,
    hala_parallel_scheduler_coordination_contracts,
    hala_parallel_scheduler_external_bridge,
    hala_parallel_scheduler_external_bridges,
    hala_parallel_scheduler_foundation_integrity_report,
    hala_parallel_scheduler_first_usable_readiness_report,
    hala_parallel_scheduler_acceptance_evidence_archive,
    hala_parallel_scheduler_formal_object,
    hala_parallel_scheduler_formal_object_payload,
    hala_parallel_scheduler_formal_objects,
    hala_parallel_scheduler_foundation_packet,
    hala_parallel_scheduler_foundation_manifest,
    hala_parallel_scheduler_acceptance_profile_archive,
    hala_parallel_scheduler_device_capability_catalog_archive,
    hala_parallel_scheduler_device_capability_catalog,
    hala_parallel_scheduler_device_topology_snapshot_archive,
    hala_parallel_scheduler_device_topology_snapshot,
    hala_parallel_scheduler_gpu_job_ticket_archive,
    hala_parallel_scheduler_gpu_job_ticket,
    hala_parallel_scheduler_gpu_job_ticket_template,
    hala_parallel_scheduler_hardware_evaluation_lanes,
    hala_parallel_scheduler_integration_targets,
    hala_parallel_scheduler_operator_promotion_list,
    hala_parallel_scheduler_pending_promotion_capability_ids,
    hala_parallel_scheduler_phase_progression,
    hala_parallel_scheduler_public_foundation_packet,
    hala_parallel_scheduler_reference_profiles,
    hala_parallel_scheduler_role_targets,
    hala_parallel_scheduler_runtime_archive_names,
    hala_parallel_scheduler_runtime_archive,
    hala_parallel_scheduler_schedule_log_archive,
    hala_parallel_scheduler_schedule_log,
    hala_parallel_scheduler_shared_foundation_recovery_point,
    hala_parallel_scheduler_shared_foundation_recovery_points,
    hala_parallel_scheduler_stage_deliverable,
    hala_parallel_scheduler_stage_deliverables,
    hala_parallel_scheduler_thread_pool_config_templates,
    hala_parallel_scheduler_task_graph_definition_spec,
    hala_parallel_scheduler_task_graph_snapshot_archive,
    hala_parallel_scheduler_task_graph_snapshot,
    hala_parallel_scheduler_topology_chain_archive,
    hala_parallel_scheduler_topology_chain,
    hala_parallel_scheduler_workspace_entry,
    hala_parallel_scheduler_workspace_route,
    hala_parallel_scheduler_workspace_routes,
    hala_parallel_scheduler_workflow_bundle_names,
    hala_parallel_scheduler_workflow_runtime,
    hala_parallel_scheduler_workflow_runtime_summary,
    hala_parallel_scheduler_workflow_runtime_summaries,
    hala_parallel_scheduler_workflow_bundles,
    hala_parallel_archive_scheduler_workspace,
    hala_parallel_thread_pool_template,
)


class SchedulerFoundationContractTests(unittest.TestCase):
    def test_task_graph_definition_spec_helper_matches_public_asset_surface(self) -> None:
        direct_spec = hala_parallel_scheduler_task_graph_definition_spec()
        generic_spec = hala_parallel_scheduler_asset("task_graph_definition_spec")

        self.assertEqual(direct_spec["object_type"], "hala.task_graph_definition_spec")
        self.assertEqual(direct_spec, generic_spec)
        self.assertEqual(direct_spec, TASK_GRAPH_DEFINITION_SPEC)

    def test_acceptance_gates_helper_matches_public_asset_surface(self) -> None:
        direct_gates = hala_parallel_scheduler_acceptance_gates()
        generic_gates = hala_parallel_scheduler_asset("scheduler_acceptance_gates")

        self.assertEqual(direct_gates["object_type"], "hala.scheduler_acceptance_gates")
        self.assertEqual(direct_gates, generic_gates)
        self.assertEqual(direct_gates, SCHEDULER_ACCEPTANCE_GATES)

    def test_acceptance_samples_helper_matches_public_asset_surface(self) -> None:
        direct_samples = hala_parallel_scheduler_acceptance_samples()
        generic_samples = hala_parallel_scheduler_asset("scheduler_acceptance_samples")

        self.assertEqual(
            direct_samples["object_type"],
            "hala.scheduler_acceptance_sample_set",
        )
        self.assertEqual(direct_samples, generic_samples)
        self.assertEqual(direct_samples, SCHEDULER_ACCEPTANCE_SAMPLES)

    def test_acceptance_gates_cover_current_frozen_sample_set(self) -> None:
        gates = hala_parallel_scheduler_acceptance_gates()
        sample_names = set(hala_parallel_scheduler_workflow_bundle_names())

        self.assertEqual(set(gates["covered_scenarios"]), sample_names)
        self.assertEqual(
            {gate["axis"] for gate in gates["gates"]},
            {
                "correctness",
                "performance_ceiling",
                "degradation_stability",
            },
        )
        self.assertEqual(
            {gate["threshold_type"] for gate in gates["gates"]},
            {"minimum"},
        )
        self.assertEqual(
            len({gate["metric"] for gate in gates["gates"]}),
            len(gates["gates"]),
        )

    def test_acceptance_profile_thresholds_are_driven_by_gates_asset(self) -> None:
        custom_gates = json.loads(json.dumps(hala_parallel_scheduler_acceptance_gates()))
        custom_gates["gates"][1]["pass_value"] = 1.01
        custom_gates["gates"][1]["stretch_goal"] = 1.02

        scheduler_assets_module._hala_parallel_scheduler_workflow_runtime_cached.cache_clear()
        self.addCleanup(
            scheduler_assets_module._hala_parallel_scheduler_workflow_runtime_cached.cache_clear
        )

        with mock.patch.object(
            scheduler_assets_module,
            "hala_parallel_scheduler_acceptance_gates",
            side_effect=lambda: json.loads(json.dumps(custom_gates)),
        ):
            runtime = scheduler_assets_module.hala_parallel_scheduler_workflow_runtime(
                "desktop_research_batch"
            )

        profile = runtime["scheduler_acceptance_profile"]
        performance_gate = next(
            gate
            for gate in profile["gates"]
            if gate["axis"] == "performance_ceiling"
        )

        self.assertEqual(profile["gate_count"], len(custom_gates["gates"]))
        self.assertEqual(performance_gate["label"], "useful_work_share")
        self.assertEqual(performance_gate["minimum_pass"], 1.01)
        self.assertEqual(performance_gate["stretch_goal"], 1.02)
        self.assertEqual(performance_gate["observed_value"], 1.0)
        self.assertFalse(profile["passes"])

    def test_fixed_template_helpers_match_public_asset_surfaces(self) -> None:
        direct_thread_pool_templates = (
            hala_parallel_scheduler_thread_pool_config_templates()
        )
        direct_catalog = hala_parallel_scheduler_device_capability_catalog_template()
        direct_topology = hala_parallel_scheduler_device_topology_snapshot_template()
        direct_ticket = hala_parallel_scheduler_gpu_job_ticket_template()

        self.assertEqual(
            direct_thread_pool_templates,
            hala_parallel_scheduler_asset("thread_pool_config_templates"),
        )
        self.assertEqual(
            direct_catalog,
            hala_parallel_scheduler_asset("device_capability_catalog_template"),
        )
        self.assertEqual(
            direct_topology,
            hala_parallel_scheduler_asset("device_topology_snapshot_template"),
        )
        self.assertEqual(
            direct_ticket,
            hala_parallel_scheduler_asset("gpu_job_ticket_template"),
        )
        self.assertEqual(direct_thread_pool_templates, THREAD_POOL_CONFIG_TEMPLATES)
        self.assertEqual(direct_catalog, DEVICE_CAPABILITY_CATALOG_TEMPLATE)
        self.assertEqual(direct_topology, DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE)
        self.assertEqual(direct_ticket, GPU_JOB_TICKET_TEMPLATE)

    def test_fixed_template_helpers_are_in_public_export_surface(self) -> None:
        for export_name in (
            "hala_parallel_scheduler_acceptance_samples",
            "hala_parallel_scheduler_device_capability_catalog_template",
            "hala_parallel_scheduler_device_topology_snapshot_template",
            "hala_parallel_scheduler_gpu_job_ticket_template",
            "hala_parallel_scheduler_formal_object",
            "hala_parallel_scheduler_formal_object_payload",
            "hala_parallel_scheduler_capability_commitment",
            "hala_parallel_scheduler_coordination_contract",
            "hala_parallel_scheduler_coordination_contracts",
            "hala_parallel_scheduler_pending_promotion_capability_ids",
            "hala_parallel_scheduler_stage_deliverable",
            "hala_parallel_scheduler_shared_foundation_recovery_point",
            "hala_parallel_scheduler_shared_foundation_recovery_points",
            "hala_parallel_scheduler_external_bridge",
            "hala_parallel_scheduler_workspace_routes",
            "hala_parallel_scheduler_workspace_route",
            "hala_parallel_scheduler_role_targets",
            "hala_parallel_scheduler_task_graph_snapshot",
            "hala_parallel_scheduler_schedule_log",
            "hala_parallel_scheduler_topology_chain",
            "hala_parallel_scheduler_device_capability_catalog",
            "hala_parallel_scheduler_device_topology_snapshot",
            "hala_parallel_scheduler_gpu_job_ticket",
            "hala_parallel_scheduler_workflow_runtime_summary",
            "hala_parallel_scheduler_workflow_runtime_summaries",
        ):
            self.assertIn(export_name, hala_parallel.__all__)
            self.assertTrue(callable(getattr(hala_parallel, export_name)))

    def test_thread_pool_config_templates_helper_matches_public_asset_surface(
        self,
    ) -> None:
        direct_templates = hala_parallel_scheduler_thread_pool_config_templates()
        generic_templates = hala_parallel_scheduler_asset("thread_pool_config_templates")

        self.assertEqual(
            direct_templates["object_type"],
            "hala.thread_pool_config_template_set",
        )
        self.assertEqual(direct_templates, generic_templates)
        self.assertEqual(direct_templates, THREAD_POOL_CONFIG_TEMPLATES)

    def test_device_capability_catalog_freezes_structured_diagnostic_records(self) -> None:
        catalog = hala_parallel_scheduler_device_capability_catalog_template()
        diagnostic_schema = catalog["entry_schema"]["diagnostic_record_schema"]
        required_fields = set(diagnostic_schema["required_fields"])

        self.assertEqual(
            required_fields,
            {
                "record_id",
                "diagnostic_tag",
                "captured_at_unix_us",
                "probe_status",
                "summary",
                "version_trace",
            },
        )
        for entry in catalog["sample_entries"]:
            diagnostic_record = entry["diagnostic_record"]

            self.assertEqual(set(diagnostic_record.keys()), required_fields)
            self.assertEqual(
                diagnostic_record["captured_at_unix_us"],
                entry["last_probe_unix_us"],
            )
            self.assertEqual(diagnostic_record["probe_status"], entry["last_status"])
            self.assertEqual(
                diagnostic_record["version_trace"],
                entry["version_trace"],
            )

    def test_foundation_packet_helper_matches_public_asset_surface(self) -> None:
        direct_packet = hala_parallel_scheduler_foundation_packet()
        generic_packet = hala_parallel_scheduler_asset("scheduler_foundation_packet")

        self.assertEqual(direct_packet["object_type"], "hala.scheduler_foundation_packet")
        self.assertEqual(direct_packet, generic_packet)
        self.assertEqual(direct_packet, SCHEDULER_FOUNDATION_PACKET)

    def test_direct_formal_asset_helpers_match_public_asset_surfaces(self) -> None:
        direct_operator_list = hala_parallel_scheduler_operator_promotion_list()
        direct_workspace_entry = hala_parallel_scheduler_workspace_entry()
        direct_foundation_manifest = hala_parallel_scheduler_foundation_manifest()
        direct_foundation_packet = hala_parallel_scheduler_foundation_packet()

        self.assertEqual(
            direct_operator_list,
            hala_parallel_scheduler_asset("operator_promotion_list"),
        )
        self.assertEqual(
            direct_workspace_entry,
            hala_parallel_scheduler_asset("scheduler_workspace_entry"),
        )
        self.assertEqual(
            direct_foundation_manifest,
            hala_parallel_scheduler_asset("scheduler_foundation_freeze_manifest"),
        )
        self.assertEqual(
            direct_foundation_packet,
            hala_parallel_scheduler_asset("scheduler_foundation_packet"),
        )
        self.assertEqual(direct_operator_list, OPERATOR_PROMOTION_LIST)
        self.assertEqual(direct_workspace_entry, SCHEDULER_WORKSPACE_ENTRY)
        self.assertEqual(
            direct_foundation_manifest,
            SCHEDULER_FOUNDATION_FREEZE_MANIFEST,
        )
        self.assertEqual(direct_foundation_packet, SCHEDULER_FOUNDATION_PACKET)

    def test_public_foundation_packet_filters_non_public_formal_objects(self) -> None:
        packet = hala_parallel_scheduler_foundation_packet()
        public_packet = hala_parallel_scheduler_public_foundation_packet()
        public_names = {
            item["object_name"] for item in public_packet["formal_objects"]
        }
        expected_public_names = {
            item["object_name"]
            for item in packet["formal_objects"]
            if item.get("commitment") == "public_mainline"
        }

        self.assertEqual(public_names, expected_public_names)
        self.assertNotIn("internal_validation_capabilities", public_packet)
        self.assertIn("thread_pool_template.desktop_research_batch", public_names)
        self.assertIn("task_graph_snapshot", public_names)
        self.assertIn("scheduler_acceptance_profile", public_names)
        self.assertTrue(
            all(
                item.get("commitment") == "public_mainline"
                for item in public_packet["capability_commitments"]
            )
        )
        self.assertTrue(
            all(
                item.get("commitment") == "public_mainline"
                for item in public_packet["formal_objects"]
            )
        )
        self.assertEqual(
            public_packet["coordination_contracts"],
            packet["coordination_contracts"],
        )
        self.assertEqual(
            public_packet["shared_foundation_recovery_points"],
            packet["shared_foundation_recovery_points"],
        )
        self.assertNotIn("runtime_alignment", public_packet)
        self.assertNotIn("shared_foundation_alignment", public_packet)

    def test_foundation_alignment_helpers_match_frozen_packet(self) -> None:
        packet = hala_parallel_scheduler_foundation_packet()
        coordination_contracts = hala_parallel_scheduler_coordination_contracts()
        recovery_points = (
            hala_parallel_scheduler_shared_foundation_recovery_points()
        )

        self.assertEqual(
            coordination_contracts,
            SCHEDULER_COORDINATION_CONTRACTS,
        )
        self.assertEqual(
            recovery_points,
            SCHEDULER_SHARED_FOUNDATION_RECOVERY_POINTS,
        )
        self.assertEqual(
            coordination_contracts,
            [
                {
                    "contract_id": str(item["contract_id"]),
                    "counterpart": str(item["counterpart"]),
                    "relationship": str(item["relationship"]),
                    "frozen_assets": tuple(
                        str(asset_name) for asset_name in item["frozen_assets"]
                    ),
                    "exit_condition": str(item["exit_condition"]),
                }
                for item in packet["coordination_contracts"]
            ],
        )
        self.assertEqual(
            recovery_points,
            [
                {
                    "scheduler_surface": str(item["scheduler_surface"]),
                    "shared_foundation": str(item["shared_foundation"]),
                    "freeze_rule": str(item["freeze_rule"]),
                    "exit_condition": str(item["exit_condition"]),
                }
                for item in packet["shared_foundation_recovery_points"]
            ],
        )

        runtime_alignment = hala_parallel_scheduler_coordination_contract(
            "runtime_error_model_alignment"
        )
        runtime_recovery = hala_parallel_scheduler_shared_foundation_recovery_point(
            "runtime_and_error_model"
        )

        self.assertIsNotNone(runtime_alignment)
        self.assertIsNotNone(runtime_recovery)
        assert runtime_alignment is not None
        assert runtime_recovery is not None
        self.assertEqual(
            runtime_alignment["counterpart"],
            "uniform runtime and error model",
        )
        self.assertIn("scheduler_foundation_packet", runtime_alignment["frozen_assets"])
        self.assertEqual(
            runtime_recovery["shared_foundation"],
            "hala.runtime.v1",
        )
        self.assertEqual(
            runtime_recovery["freeze_rule"],
            "reuse the shared runtime contract and diagnostic tags directly",
        )

    def test_formal_object_lookup_preserves_frozen_metadata_and_payloads(self) -> None:
        formal_object = hala_parallel_scheduler_formal_object(
            "thread_pool_template.desktop_research_batch"
        )

        self.assertIsNotNone(formal_object)
        assert formal_object is not None
        self.assertIn(formal_object, hala_parallel_scheduler_formal_objects())
        self.assertEqual(formal_object["object_type"], "hala.thread_pool_config_template")
        self.assertEqual(
            formal_object["asset_path"],
            "assets/thread_pool_config_templates.json#/templates/desktop_research_batch",
        )

        self.assertEqual(
            hala_parallel_scheduler_formal_object_payload(
                "thread_pool_template.desktop_research_batch"
            ),
            hala_parallel_thread_pool_template("desktop_research_batch"),
        )
        self.assertEqual(
            hala_parallel_scheduler_formal_object_payload(
                "scheduler_acceptance_profile"
            ),
            hala_parallel_scheduler_runtime_archive("scheduler_acceptance_profile"),
        )
        self.assertIsNone(
            hala_parallel_scheduler_formal_object("missing_formal_object")
        )
        self.assertIsNone(
            hala_parallel_scheduler_formal_object_payload("missing_formal_object")
        )

    def test_capability_commitment_helpers_track_pending_first_usable_promotions(
        self,
    ) -> None:
        commitments = hala_parallel_scheduler_capability_commitments()
        public_commitment = hala_parallel_scheduler_capability_commitment(
            "operator_promotion_inventory"
        )
        commitment = hala_parallel_scheduler_capability_commitment(
            "work_stealing_scheduler"
        )

        self.assertEqual(commitments, SCHEDULER_CAPABILITY_COMMITMENTS)
        self.assertIsNotNone(public_commitment)
        assert public_commitment is not None
        self.assertIn(public_commitment, commitments)
        self.assertEqual(public_commitment["commitment"], "public_mainline")
        self.assertEqual(public_commitment["stage"], "foundation_freeze")
        self.assertEqual(public_commitment["promotion_stage"], "")
        self.assertEqual(
            public_commitment["related_workflows"],
            (
                "desktop_research_batch",
                "interactive_realtime_analysis",
                "gpu_submission_recovery",
            ),
        )
        self.assertEqual(public_commitment["entry_criteria"], ())
        self.assertIsNotNone(commitment)
        assert commitment is not None
        self.assertIn(commitment, commitments)
        self.assertEqual(commitment["commitment"], "internal_validation")
        self.assertEqual(commitment["stage"], "foundation_freeze")
        self.assertEqual(commitment["promotion_stage"], "first_usable_capabilities")
        self.assertIn("scheduler_topology_chain", commitment["related_objects"])
        self.assertEqual(commitment["related_workflows"], ())
        self.assertIn(
            "cpu heavy graph shows positive tail latency improvement",
            commitment["entry_criteria"],
        )
        self.assertEqual(
            hala_parallel_scheduler_pending_promotion_capability_ids(),
            SCHEDULER_PENDING_PROMOTION_CAPABILITY_IDS,
        )
        self.assertEqual(
            hala_parallel_scheduler_pending_promotion_capability_ids(),
            ("topological_sort_mainline", "work_stealing_scheduler"),
        )
        self.assertIsNone(
            hala_parallel_scheduler_capability_commitment("missing_capability")
        )

    def test_stage_deliverable_lookup_preserves_frozen_contracts(self) -> None:
        deliverable = hala_parallel_scheduler_stage_deliverable(
            "scheduler_public_workflow_bundles"
        )

        self.assertIsNotNone(deliverable)
        assert deliverable is not None
        self.assertIn(deliverable, hala_parallel_scheduler_stage_deliverables())
        self.assertEqual(deliverable["category"], "public_sample")
        self.assertEqual(deliverable["asset_path"], "workflow_bundles")
        self.assertEqual(deliverable["stage"], "foundation_freeze")
        self.assertEqual(deliverable["commitment"], "public_mainline")
        self.assertEqual(
            deliverable["audience"],
            (
                "runtime_and_performance_architect",
                "parallel_algorithm_engineer",
            ),
        )
        self.assertIsNone(
            hala_parallel_scheduler_stage_deliverable("missing_deliverable")
        )

    def test_external_bridge_lookup_matches_current_frozen_collection(self) -> None:
        self.assertEqual(hala_parallel_scheduler_external_bridges(), [])
        self.assertIsNone(hala_parallel_scheduler_external_bridge("missing_bridge"))

    def test_workspace_route_helpers_freeze_workspace_integration_contracts(
        self,
    ) -> None:
        routes = hala_parallel_scheduler_workspace_routes()
        desktop_route = hala_parallel_scheduler_workspace_route(
            "hala.scheduler.foundation.desktop_workspace"
        )
        unified_route = hala_parallel_scheduler_workspace_route(
            "hala.scheduler.foundation.unified_scheduler"
        )
        project_route = hala_parallel_scheduler_workspace_route(
            "hala.scheduler.foundation.project_space"
        )

        self.assertEqual(routes, SCHEDULER_WORKSPACE_ROUTES)
        self.assertEqual(len(routes), len(SCHEDULER_WORKSPACE_ENTRY["routes"]))
        self.assertIsNotNone(desktop_route)
        self.assertIsNotNone(unified_route)
        self.assertIsNotNone(project_route)
        assert desktop_route is not None
        assert unified_route is not None
        assert project_route is not None
        self.assertIn(desktop_route, routes)
        self.assertIn(unified_route, routes)
        self.assertIn(project_route, routes)
        self.assertEqual(desktop_route["target"], "desktop_shell.workspace")
        self.assertEqual(desktop_route["source"], "workflow_bundles")
        self.assertEqual(
            desktop_route["object_types"],
            (
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ),
        )
        self.assertEqual(unified_route["target"], "unified_task_scheduler")
        self.assertEqual(unified_route["source"], "workflow_runtime")
        self.assertEqual(
            unified_route["object_types"],
            (
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ),
        )
        self.assertEqual(project_route["target"], "project_space")
        self.assertEqual(project_route["source"], "workflow_bundles")
        self.assertEqual(
            project_route["object_types"],
            (
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ),
        )
        self.assertIsNone(hala_parallel_scheduler_workspace_route("missing_route"))

    def test_role_targets_helper_matches_foundation_packet_projection(self) -> None:
        role_targets = hala_parallel_scheduler_role_targets()

        self.assertEqual(
            role_targets,
            tuple(SCHEDULER_FOUNDATION_PACKET["role_targets"]),
        )
        self.assertEqual(role_targets, SCHEDULER_ROLE_TARGETS)
        self.assertEqual(
            role_targets,
            (
                "runtime_and_performance_architect",
                "parallel_algorithm_engineer",
            ),
        )

    def test_foundation_packet_projection_helpers_match_frozen_packet(self) -> None:
        integration_targets = hala_parallel_scheduler_integration_targets()
        reference_profiles = hala_parallel_scheduler_reference_profiles()
        hardware_lanes = hala_parallel_scheduler_hardware_evaluation_lanes()
        phase_progression = hala_parallel_scheduler_phase_progression()

        self.assertEqual(
            integration_targets,
            tuple(SCHEDULER_FOUNDATION_PACKET["integration_targets"]),
        )
        self.assertEqual(integration_targets, SCHEDULER_INTEGRATION_TARGETS)
        self.assertEqual(
            integration_targets,
            (
                "desktop_shell.workspace",
                "unified_task_scheduler",
                "project_space",
            ),
        )

        self.assertEqual(
            reference_profiles,
            tuple(SCHEDULER_FOUNDATION_PACKET["reference_profiles"]),
        )
        self.assertEqual(reference_profiles, SCHEDULER_REFERENCE_PROFILES)
        self.assertEqual(
            reference_profiles,
            (
                "scheduler_workflow_bundle_baseline",
                "scheduler_gpu_job_ticket_schema_baseline",
                "scheduler_device_capability_floor_baseline",
            ),
        )

        self.assertEqual(
            hardware_lanes,
            tuple(SCHEDULER_FOUNDATION_PACKET["hardware_evaluation_lanes"]),
        )
        self.assertEqual(hardware_lanes, SCHEDULER_HARDWARE_EVALUATION_LANES)
        self.assertEqual(
            hardware_lanes,
            (
                "avx2_baseline",
                "avx512_degradation_lane",
                "gpu_submission_recovery_lane",
                "numa_affinity_lane",
            ),
        )

        self.assertEqual(
            phase_progression,
            list(SCHEDULER_FOUNDATION_PACKET["phase_progression"]),
        )
        self.assertEqual(phase_progression, SCHEDULER_PHASE_PROGRESSION)
        self.assertEqual(
            phase_progression,
            [
                {
                    "stage": "foundation_freeze",
                    "focus": "freeze object semantics acceptance samples shared foundation recovery points and integration interfaces",
                },
                {
                    "stage": "first_usable_capabilities",
                    "focus": "promote work stealing scheduler and topology chain into the first public capability set",
                },
                {
                    "stage": "cross_module_coordination",
                    "focus": "close coupling with task graph modeling thread pool tuning gpu backend and workspace ingestion",
                },
                {
                    "stage": "performance_closure",
                    "focus": "finalize hardware promotion baseline degradation paths and benchmark closure",
                },
            ],
        )

    def test_runtime_direct_helpers_match_workflow_runtime_projection(self) -> None:
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names():
            runtime = hala_parallel_scheduler_workflow_runtime(workflow_name)

            self.assertEqual(
                hala_parallel_scheduler_task_graph_snapshot(workflow_name),
                runtime["task_graph_snapshot"],
            )
            self.assertEqual(
                hala_parallel_scheduler_schedule_log(workflow_name),
                runtime["schedule_log"],
            )
            self.assertEqual(
                hala_parallel_scheduler_topology_chain(workflow_name),
                runtime["scheduler_topology_chain"],
            )
            self.assertEqual(
                hala_parallel_scheduler_device_capability_catalog(workflow_name),
                runtime["device_capability_catalog"],
            )
            self.assertEqual(
                hala_parallel_scheduler_device_topology_snapshot(workflow_name),
                runtime["device_topology_snapshot"],
            )
            self.assertEqual(
                hala_parallel_scheduler_gpu_job_ticket(workflow_name),
                runtime["gpu_job_ticket"],
            )
            self.assertEqual(
                hala_parallel_scheduler_workflow_runtime_summary(workflow_name),
                runtime["workflow_runtime_summary"],
            )

    def test_workflow_runtime_summaries_freeze_compare_ready_execution_paths(
        self,
    ) -> None:
        summaries = hala_parallel_scheduler_workflow_runtime_summaries()

        self.assertEqual(
            summaries,
            SCHEDULER_WORKFLOW_RUNTIME_SUMMARIES,
        )
        self.assertEqual(
            set(summaries),
            set(hala_parallel_scheduler_workflow_bundle_names()),
        )

        for workflow_name, summary in summaries.items():
            runtime = hala_parallel_scheduler_workflow_runtime(workflow_name)
            schedule_log = runtime["schedule_log"]
            profile = runtime["scheduler_acceptance_profile"]
            evidence = runtime["scheduler_acceptance_evidence"]

            self.assertEqual(
                summary["object_type"],
                "hala.scheduler_workflow_runtime_summary",
            )
            self.assertEqual(
                summary["task_order"],
                evidence["actual_topology_order"],
            )
            self.assertEqual(
                summary["expected_task_order"],
                evidence["expected_topology_order"],
            )
            self.assertTrue(summary["topology_order_matches"])
            self.assertEqual(
                summary["trace_record_count"],
                schedule_log["record_count"],
            )
            self.assertEqual(
                summary["expected_trace_record_count"],
                evidence["expected_trace_record_count"],
            )
            self.assertEqual(
                summary["acceptance_passes"],
                profile["passes"],
            )
            self.assertEqual(
                len(summary["acceptance_gates"]),
                profile["gate_count"],
            )
            self.assertEqual(
                set(summary["integration_targets"]),
                set(hala_parallel_scheduler_integration_targets()),
            )
            self.assertEqual(
                summary["runtime_contract"],
                runtime["task_graph_snapshot"]["runtime_contract"],
            )
            self.assertEqual(
                summary["error_contract"],
                runtime["task_graph_snapshot"]["error_contract"],
            )

        self.assertEqual(
            summaries["gpu_submission_recovery"]["retry_failure_event_count"],
            1,
        )
        self.assertGreater(
            summaries["desktop_research_batch"]["degradation_event_count"],
            0,
        )
        self.assertTrue(
            summaries["interactive_realtime_analysis"]["gpu_ticket_present"],
        )

    def test_runtime_objects_reuse_shared_runtime_error_contracts(self) -> None:
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names():
            runtime = hala_parallel_scheduler_workflow_runtime(workflow_name)
            snapshot = runtime["task_graph_snapshot"]
            schedule_log = runtime["schedule_log"]
            acceptance_profile = runtime["scheduler_acceptance_profile"]
            gpu_job_ticket = runtime["gpu_job_ticket"]

            self.assertEqual(schedule_log["diagnostic_tag"], "foundation-freeze")
            self.assertEqual(schedule_log["version_trace"], "freeze.1")
            self.assertEqual(
                schedule_log["runtime_contract"],
                snapshot["runtime_contract"],
            )
            self.assertEqual(
                schedule_log["error_contract"],
                snapshot["error_contract"],
            )

            self.assertEqual(acceptance_profile["diagnostic_tag"], "foundation-freeze")
            self.assertEqual(acceptance_profile["version_trace"], "freeze.1")
            self.assertEqual(
                acceptance_profile["runtime_contract"],
                snapshot["runtime_contract"],
            )
            self.assertEqual(
                acceptance_profile["error_contract"],
                snapshot["error_contract"],
            )

            self.assertIsNotNone(gpu_job_ticket)
            self.assertTrue(gpu_job_ticket["diagnostic_tag"])
            self.assertEqual(gpu_job_ticket["version_trace"], "freeze.1")
            self.assertEqual(
                gpu_job_ticket["runtime_contract"],
                snapshot["runtime_contract"],
            )
            self.assertEqual(
                gpu_job_ticket["error_contract"],
                snapshot["error_contract"],
            )

    def test_acceptance_evidence_is_self_describing_across_runtime_and_archive(
        self,
    ) -> None:
        archive = hala_parallel_scheduler_acceptance_evidence_archive()

        self.assertEqual(
            archive["object_type"],
            "hala.scheduler_acceptance_evidence_archive",
        )
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names():
            runtime = hala_parallel_scheduler_workflow_runtime(workflow_name)
            evidence = hala_parallel_scheduler_acceptance_evidence(workflow_name)

            self.assertEqual(
                evidence["object_type"], "hala.scheduler_acceptance_evidence"
            )
            self.assertEqual(evidence["schema_version"], 1)
            self.assertEqual(
                evidence["graph_id"], runtime["task_graph_snapshot"]["graph_id"]
            )
            self.assertEqual(
                evidence["runtime_contract"],
                runtime["task_graph_snapshot"]["runtime_contract"],
            )
            self.assertEqual(
                evidence["error_contract"],
                runtime["task_graph_snapshot"]["error_contract"],
            )
            self.assertEqual(
                evidence,
                runtime["scheduler_acceptance_evidence"],
            )

        for entry in archive["entries"]:
            self.assertEqual(
                entry["payload"]["object_type"],
                "hala.scheduler_acceptance_evidence",
            )

    def test_schedule_logs_capture_degradation_and_retry_failure_paths(self) -> None:
        desktop_log = hala_parallel_scheduler_schedule_log("desktop_research_batch")
        interactive_log = hala_parallel_scheduler_schedule_log(
            "interactive_realtime_analysis"
        )
        recovery_log = hala_parallel_scheduler_schedule_log("gpu_submission_recovery")

        desktop_events = [record["event"] for record in desktop_log["records"]]
        interactive_events = [record["event"] for record in interactive_log["records"]]
        recovery_events = [record["event"] for record in recovery_log["records"]]

        self.assertEqual(desktop_log["record_count"], 24)
        self.assertEqual(interactive_log["record_count"], 17)
        self.assertEqual(recovery_log["record_count"], 20)
        self.assertIn("degraded", desktop_events)
        self.assertNotIn("failed", desktop_events)
        self.assertIn("degraded", interactive_events)
        self.assertNotIn("failed", interactive_events)
        self.assertIn("failed", recovery_events)
        self.assertIn("degraded", recovery_events)
        self.assertEqual(
            next(
                record["status"]
                for record in recovery_log["records"]
                if record["event"] == "failed"
            ),
            -23,
        )

    def test_runtime_archive_direct_helpers_match_generic_archive_surface(self) -> None:
        archive_helpers = (
            ("task_graph_snapshot", hala_parallel_scheduler_task_graph_snapshot_archive),
            ("schedule_log", hala_parallel_scheduler_schedule_log_archive),
            ("scheduler_topology_chain", hala_parallel_scheduler_topology_chain_archive),
            (
                "device_capability_catalog",
                hala_parallel_scheduler_device_capability_catalog_archive,
            ),
            (
                "device_topology_snapshot",
                hala_parallel_scheduler_device_topology_snapshot_archive,
            ),
            ("gpu_job_ticket", hala_parallel_scheduler_gpu_job_ticket_archive),
            (
                "scheduler_acceptance_profile",
                hala_parallel_scheduler_acceptance_profile_archive,
            ),
            (
                "scheduler_acceptance_evidence",
                hala_parallel_scheduler_acceptance_evidence_archive,
            ),
        )

        for archive_name, helper in archive_helpers:
            with self.subTest(archive_name=archive_name):
                self.assertEqual(
                    helper(),
                    hala_parallel_scheduler_runtime_archive(archive_name),
                )

    def test_runtime_archives_freeze_traceable_archive_metadata(self) -> None:
        workflow_count = len(hala_parallel_scheduler_workflow_bundle_names())

        for archive_name in hala_parallel_scheduler_runtime_archive_names():
            with self.subTest(archive_name=archive_name):
                archive = hala_parallel_scheduler_runtime_archive(archive_name)

                self.assertEqual(archive["schema_version"], 1)
                self.assertEqual(archive["freeze_stage"], 1)
                self.assertEqual(archive["diagnostic_tag"], "foundation-freeze")
                self.assertEqual(archive["version_trace"], "freeze.1")
                self.assertEqual(archive["runtime_contract"], "hala.runtime.v1")
                self.assertEqual(archive["error_contract"], "hala.error.v1")
                self.assertEqual(archive["workflow_count"], workflow_count)
                self.assertEqual(archive["entry_count"], workflow_count)

    def test_workflow_bundles_reuse_direct_fixed_helper_surfaces(self) -> None:
        direct_spec = hala_parallel_scheduler_task_graph_definition_spec()
        direct_gates = hala_parallel_scheduler_acceptance_gates()
        direct_catalog = hala_parallel_scheduler_device_capability_catalog_template()
        direct_topology = hala_parallel_scheduler_device_topology_snapshot_template()
        direct_ticket = hala_parallel_scheduler_gpu_job_ticket_template()
        direct_operator_list = hala_parallel_scheduler_operator_promotion_list()
        direct_workspace_entry = hala_parallel_scheduler_workspace_entry()
        direct_foundation_manifest = hala_parallel_scheduler_foundation_manifest()
        direct_foundation_packet = hala_parallel_scheduler_foundation_packet()
        bundles = hala_parallel_scheduler_workflow_bundles()

        self.assertEqual(
            set(bundles.keys()),
            set(hala_parallel_scheduler_workflow_bundle_names()),
        )
        for bundle in bundles.values():
            self.assertEqual(bundle["task_graph_definition_spec"], direct_spec)
            self.assertEqual(
                bundle["device_capability_catalog_template"], direct_catalog
            )
            self.assertEqual(
                bundle["device_topology_snapshot_template"], direct_topology
            )
            self.assertEqual(bundle["gpu_job_ticket_template"], direct_ticket)
            self.assertEqual(bundle["operator_promotion_list"], direct_operator_list)
            self.assertEqual(bundle["workspace_entry"], direct_workspace_entry)
            self.assertEqual(bundle["acceptance_gates"], direct_gates)
            self.assertEqual(bundle["foundation_manifest"], direct_foundation_manifest)
            self.assertEqual(bundle["foundation_packet"], direct_foundation_packet)

    def test_first_usable_readiness_report_is_promotion_ready(self) -> None:
        coverage = hala_parallel_scheduler_stage_deliverables()
        report = hala_parallel_scheduler_first_usable_readiness_report()

        self.assertTrue(
            any(item["category"] == "function" for item in coverage),
        )
        self.assertEqual(report["target_stage"], "first_usable_capabilities")
        self.assertEqual(report["status"], "ready")
        self.assertEqual(report["external_bridge_count"], 0)
        self.assertEqual(report["blocking_bridge_ids"], ())
        self.assertEqual(report["blocking_reasons"], ())
        self.assertEqual(
            report["pending_promotion_capability_ids"],
            hala_parallel_scheduler_pending_promotion_capability_ids(),
        )
        self.assertIn(
            "work_stealing_scheduler",
            report["pending_promotion_capability_ids"],
        )
        self.assertIn(
            "topological_sort_mainline",
            report["pending_promotion_capability_ids"],
        )

    def test_foundation_integrity_report_covers_public_assets_and_runtime_outputs(
        self,
    ) -> None:
        report = hala_parallel_scheduler_foundation_integrity_report()

        self.assertTrue(report["passes"])
        self.assertEqual(report["issues"], [])
        self.assertEqual(
            tuple(report["required_runtime_objects"]),
            (
                "task_graph_snapshot",
                "schedule_log",
                "scheduler_topology_chain",
                "device_capability_catalog",
                "device_topology_snapshot",
                "gpu_job_ticket",
                "scheduler_acceptance_profile",
                "scheduler_acceptance_evidence",
            ),
        )
        self.assertEqual(report["runtime_archive_count"], 8)

    def test_workspace_view_surface_covers_frozen_scheduler_assets(self) -> None:
        workspace_entry = hala_parallel_scheduler_workspace_entry()

        for required_asset in (
            "assets/task_graph_definition_spec.json",
            "assets/thread_pool_config_templates.json",
            "assets/device_capability_catalog_template.json",
            "assets/device_topology_snapshot_template.json",
            "assets/gpu_job_ticket_template.json",
            "assets/operator_promotion_list.json",
            "assets/scheduler_foundation_packet.json",
            "workflow_runtime/task_graph_snapshot.json",
            "workflow_runtime/device_capability_catalog.json",
            "workflow_runtime/gpu_job_ticket.json",
            "workflow_runtime/scheduler_acceptance_profile.json",
            "workflow_runtime/scheduler_acceptance_evidence.json",
        ):
            self.assertIn(required_asset, workspace_entry["view_assets"])

    def test_archive_workspace_materializes_formal_object_payloads(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            written = hala_parallel_archive_scheduler_workspace(temp_dir)
            template_key = (
                "formal_object_payload:thread_pool_template.desktop_research_batch"
            )
            runtime_key = "formal_object_payload:scheduler_acceptance_profile"

            self.assertIn(template_key, written)
            self.assertIn(runtime_key, written)
            self.assertIn("workflow_runtime_summary", written)

            template_path = Path(written[template_key])
            runtime_path = Path(written[runtime_key])
            summary_path = Path(written["workflow_runtime_summary"])
            self.assertTrue(template_path.exists())
            self.assertTrue(runtime_path.exists())
            self.assertTrue(summary_path.exists())
            self.assertEqual(
                json.loads(template_path.read_text(encoding="utf-8")),
                hala_parallel_scheduler_formal_object_payload(
                    "thread_pool_template.desktop_research_batch"
                ),
            )
            self.assertEqual(
                json.loads(runtime_path.read_text(encoding="utf-8")),
                hala_parallel_scheduler_formal_object_payload(
                    "scheduler_acceptance_profile"
                ),
            )
            self.assertEqual(
                json.loads(summary_path.read_text(encoding="utf-8")),
                hala_parallel_scheduler_workflow_runtime_summaries(),
            )


if __name__ == "__main__":
    unittest.main()
