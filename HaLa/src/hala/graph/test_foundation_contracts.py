import unittest

from hala.graph import (
    GraphObjectWarehouse,
    hala_graph_acceptance_case,
    hala_graph_acceptance_case_workspace_record,
    hala_graph_acceptance_case_workspace_records,
    hala_graph_acceptance_cases,
    hala_graph_builtin_workspace_records,
    hala_graph_bridge_plan,
    hala_graph_bridge_plan_workspace_record,
    hala_graph_bridge_plan_workspace_records,
    hala_graph_bridge_plans,
    hala_graph_capability_commitment,
    hala_graph_capability_commitment_workspace_record,
    hala_graph_capability_commitment_workspace_records,
    hala_graph_capability_commitments,
    hala_graph_compare_builtin_warehouses,
    hala_graph_external_bridge_policy,
    hala_graph_external_bridge_policy_workspace_record,
    hala_graph_first_usable_workspace_records,
    hala_graph_first_usable_promotion_gate,
    hala_graph_first_usable_promotion_gate_workspace_record,
    hala_graph_first_usable_promotion_gates,
    hala_graph_first_usable_readiness_workspace_record,
    hala_graph_first_usable_readiness_report,
    hala_graph_freeze_readiness_report,
    hala_graph_freeze_readiness_workspace_record,
    hala_graph_formal_asset_return_path,
    hala_graph_formal_asset_return_path_for_target_object,
    hala_graph_formal_asset_return_path_workspace_record,
    hala_graph_formal_asset_return_path_workspace_records,
    hala_graph_formal_asset_return_paths,
    hala_graph_formal_asset_return_paths_for_source_object,
    hala_graph_formal_asset_return_paths_for_workflow,
    hala_graph_foundation_acceptance_result,
    hala_graph_foundation_acceptance_result_workspace_record,
    hala_graph_foundation_acceptance_result_workspace_records,
    hala_graph_foundation_acceptance_results,
    hala_graph_hardware_plan,
    hala_graph_hardware_plan_bundle,
    hala_graph_hardware_plan_workspace_record,
    hala_graph_hardware_plan_workspace_records,
    hala_graph_hardware_plans,
    hala_graph_public_sample_package,
    hala_graph_public_sample_package_workspace_record,
    hala_graph_public_sample_package_workspace_records,
    hala_graph_public_sample_packages,
    hala_graph_public_sample_packages_for_object,
    hala_graph_public_sample_packages_for_workflow,
    hala_graph_formal_object,
    hala_graph_formal_object_workspace_record,
    hala_graph_formal_object_workspace_records,
    hala_graph_formal_objects,
    hala_graph_stage_deliverable,
    hala_graph_stage_deliverables,
    hala_graph_stage_deliverable_workspace_record,
    hala_graph_stage_deliverable_workspace_records,
    hala_graph_stage_checklist,
    hala_graph_stage_checklist_item,
    hala_graph_stage_checklist_workspace_record,
    hala_graph_stage_checklist_workspace_records,
    hala_graph_load_builtin_path_task,
    hala_graph_load_builtin_replay_set,
    hala_graph_load_builtin_warehouse,
    hala_graph_promotion_rule,
    hala_graph_promotion_rule_workspace_record,
    hala_graph_promotion_rule_workspace_records,
    hala_graph_public_sample_bundle,
    hala_graph_promotion_rules,
    hala_graph_promotion_rules_for_stage,
    hala_graph_table_contract,
    hala_graph_table_contract_bundle,
    hala_graph_table_contract_columns,
    hala_graph_table_contract_for_warehouse,
    hala_graph_table_contract_workspace_record,
    hala_graph_table_contract_workspace_records,
    hala_graph_table_contracts,
    hala_graph_table_contracts_ready_for_warehouse,
    hala_graph_table_contracts_for_warehouse,
    hala_graph_template_asset,
    hala_graph_template_assets,
    hala_graph_template_assets_for_object,
    hala_graph_template_assets_for_workflow,
    hala_graph_template_asset_workspace_record,
    hala_graph_template_asset_workspace_records,
    hala_graph_user_role_profile,
    hala_graph_user_role_profile_workspace_record,
    hala_graph_user_role_profile_workspace_records,
    hala_graph_user_role_profiles,
    hala_graph_warehouse_from_table_rows,
    hala_graph_warehouse_table_row_bundle,
    hala_graph_warehouse_table_rows,
    hala_graph_workspace_entry_routes,
    hala_graph_workspace_route,
    hala_graph_workspace_route_workspace_record,
    hala_graph_workspace_route_workspace_records,
    hala_graph_workspace_routes_for_object,
    hala_graph_workspace_routes_for_target,
    hala_graph_workspace_routes_for_workflow,
)


class GraphFoundationContractTests(unittest.TestCase):
    def test_acceptance_case_helpers_project_public_cases_into_workspace_records(self) -> None:
        acceptance_case = hala_graph_acceptance_cases()[0]
        record = hala_graph_acceptance_case_workspace_record(acceptance_case.case_id)
        records = hala_graph_acceptance_case_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_acceptance_case"
        )

        self.assertEqual(
            hala_graph_acceptance_case(acceptance_case.case_id),
            acceptance_case,
        )
        self.assertEqual(record, acceptance_case.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_acceptance_case")
        self.assertEqual(
            {item["payload"]["case_id"] for item in records},
            {item.case_id for item in hala_graph_acceptance_cases()},
        )
        self.assertEqual(
            {item["payload"]["case_id"] for item in builtin_records},
            {item.case_id for item in hala_graph_acceptance_cases()},
        )

        with self.assertRaises(KeyError):
            hala_graph_acceptance_case("missing-acceptance-case")

        with self.assertRaises(KeyError):
            hala_graph_acceptance_case_workspace_record("missing-acceptance-case")

    def test_capability_commitment_helpers_project_commitments_into_workspace_records(
        self,
    ) -> None:
        commitment = hala_graph_capability_commitments()[0]
        record = hala_graph_capability_commitment_workspace_record(commitment.capability_id)
        records = hala_graph_capability_commitment_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_capability_commitment"
        )

        self.assertEqual(
            hala_graph_capability_commitment(commitment.capability_id),
            commitment,
        )
        self.assertEqual(record, commitment.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_capability_commitment")
        self.assertEqual(record["payload"]["capability_id"], commitment.capability_id)
        self.assertEqual(
            {item["payload"]["capability_id"] for item in records},
            {item.capability_id for item in hala_graph_capability_commitments()},
        )
        self.assertEqual(
            {item["payload"]["capability_id"] for item in builtin_records},
            {item.capability_id for item in hala_graph_capability_commitments()},
        )

        with self.assertRaises(KeyError):
            hala_graph_capability_commitment("missing-capability-commitment")

        with self.assertRaises(KeyError):
            hala_graph_capability_commitment_workspace_record(
                "missing-capability-commitment"
            )

    def test_user_role_profile_helpers_project_profiles_into_workspace_records(
        self,
    ) -> None:
        profile = hala_graph_user_role_profiles()[0]
        record = hala_graph_user_role_profile_workspace_record(profile.role_id)
        records = hala_graph_user_role_profile_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_user_role_profile"
        )

        self.assertEqual(hala_graph_user_role_profile(profile.role_id), profile)
        self.assertEqual(record, profile.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_user_role_profile")
        self.assertEqual(record["payload"]["role_id"], profile.role_id)
        self.assertEqual(
            {item["payload"]["role_id"] for item in records},
            {item.role_id for item in hala_graph_user_role_profiles()},
        )
        self.assertEqual(
            {item["payload"]["role_id"] for item in builtin_records},
            {item.role_id for item in hala_graph_user_role_profiles()},
        )

        with self.assertRaises(KeyError):
            hala_graph_user_role_profile("missing-user-role-profile")

        with self.assertRaises(KeyError):
            hala_graph_user_role_profile_workspace_record("missing-user-role-profile")

    def test_template_asset_lookup_matches_bundle_projection(self) -> None:
        template = hala_graph_template_asset("transport_replay_path_template")
        workflow_templates = hala_graph_template_assets_for_workflow(
            "path_and_flow_problem_solving"
        )
        object_templates = hala_graph_template_assets_for_object(
            "graph-warehouse-transport-base-v1"
        )
        record = hala_graph_template_asset_workspace_record(template.template_id)
        records = hala_graph_template_asset_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_template_asset"
        )

        self.assertEqual(
            template,
            next(
                item
                for item in hala_graph_template_assets()
                if item.template_id == "transport_replay_path_template"
            ),
        )
        self.assertEqual(
            template.asset_path,
            "rsrc/hala-graph/assets/transport_replay_template.json",
        )
        self.assertEqual(
            tuple(item.template_id for item in workflow_templates),
            ("transport_replay_path_template",),
        )
        self.assertEqual(
            tuple(item.template_id for item in object_templates),
            ("transport_replay_path_template",),
        )
        self.assertEqual(
            hala_graph_template_assets_for_workflow("missing-workflow"),
            (),
        )
        self.assertEqual(
            hala_graph_template_assets_for_object("missing-object"),
            (),
        )
        self.assertEqual(record, template.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_template_asset")
        self.assertEqual(
            {item["payload"]["template_id"] for item in records},
            {item.template_id for item in hala_graph_template_assets() if item.public},
        )
        self.assertEqual(
            {item["payload"]["template_id"] for item in builtin_records},
            {item.template_id for item in hala_graph_template_assets() if item.public},
        )

        with self.assertRaises(KeyError):
            hala_graph_template_asset("missing-template")

        with self.assertRaises(KeyError):
            hala_graph_template_asset_workspace_record("missing-template")

    def test_table_contract_helpers_project_contracts_into_workspace_records(self) -> None:
        bundle = hala_graph_table_contract_bundle()
        contract = hala_graph_table_contract("transport_graph_edge_table_parquet")
        record = hala_graph_table_contract_workspace_record(contract.contract_id)
        records = hala_graph_table_contract_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_table_contract"
        )
        node_contract = hala_graph_table_contract_for_warehouse(
            "graph-warehouse-transport-base-v1",
            "node_table",
        )
        edge_contract = hala_graph_table_contract_for_warehouse(
            "graph-warehouse-transport-base-v1",
            "edge_table",
        )
        warehouse_contracts = hala_graph_table_contracts_for_warehouse(
            "graph-warehouse-transport-base-v1"
        )

        self.assertEqual(bundle.bundle_id, "graph_table_contracts_v1")
        self.assertEqual(bundle.contracts, hala_graph_table_contracts())
        self.assertEqual(
            contract,
            next(
                item
                for item in hala_graph_table_contracts()
                if item.contract_id == "transport_graph_edge_table_parquet"
            ),
        )
        self.assertEqual(contract.table_role, "edge_table")
        self.assertEqual(contract.storage_format, "parquet")
        self.assertEqual(node_contract.contract_id, "transport_graph_node_table_parquet")
        self.assertEqual(edge_contract, contract)
        self.assertEqual(record, contract.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_table_contract")
        self.assertEqual(record["payload"]["contract_id"], contract.contract_id)
        self.assertEqual(
            {item["payload"]["contract_id"] for item in records},
            {item.contract_id for item in hala_graph_table_contracts()},
        )
        self.assertEqual(
            {item["payload"]["contract_id"] for item in builtin_records},
            {item.contract_id for item in hala_graph_table_contracts()},
        )
        self.assertEqual(
            {item.contract_id for item in warehouse_contracts},
            {
                "transport_graph_node_table_parquet",
                "transport_graph_edge_table_parquet",
            },
        )
        self.assertTrue(
            all(
                "graph-warehouse-transport-base-v1" in item.object_ids
                for item in warehouse_contracts
            )
        )
        self.assertTrue(
            hala_graph_table_contracts_ready_for_warehouse("graph-warehouse-transport-base-v1")
        )
        self.assertTrue(
            hala_graph_table_contracts_ready_for_warehouse(
                "graph-warehouse-transport-replayed-v1"
            )
        )
        self.assertFalse(hala_graph_table_contracts_ready_for_warehouse("missing-warehouse"))

        with self.assertRaises(KeyError):
            hala_graph_table_contract("missing-table-contract")

        with self.assertRaises(KeyError):
            hala_graph_table_contract_for_warehouse(
                "graph-warehouse-transport-base-v1",
                "adjacency_table",
            )

        with self.assertRaises(KeyError):
            hala_graph_table_contract_workspace_record("missing-table-contract")

    def test_hardware_plan_helpers_project_lanes_into_workspace_records(self) -> None:
        bundle = hala_graph_hardware_plan_bundle()
        plan = hala_graph_hardware_plan("avx512_sparse_batch_processing")
        record = hala_graph_hardware_plan_workspace_record(plan.lane_id)
        records = hala_graph_hardware_plan_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_hardware_plan"
        )

        self.assertEqual(bundle.bundle_id, "graph_hardware_plans_v1")
        self.assertEqual(bundle.plans, hala_graph_hardware_plans())
        self.assertEqual(
            plan,
            next(
                item
                for item in hala_graph_hardware_plans()
                if item.lane_id == "avx512_sparse_batch_processing"
            ),
        )
        self.assertEqual(plan.target_capability, "avx512_sparse_batch_lane_eval")
        self.assertEqual(plan.scheduler_lane, "graph.foundation.cpu.avx512")
        self.assertEqual(record, plan.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_hardware_plan")
        self.assertEqual(record["payload"]["lane_id"], plan.lane_id)
        self.assertEqual(
            {item["payload"]["lane_id"] for item in records},
            {item.lane_id for item in hala_graph_hardware_plans()},
        )
        self.assertEqual(
            {item["payload"]["lane_id"] for item in builtin_records},
            {item.lane_id for item in hala_graph_hardware_plans()},
        )

        with self.assertRaises(KeyError):
            hala_graph_hardware_plan("missing-hardware-lane")

        with self.assertRaises(KeyError):
            hala_graph_hardware_plan_workspace_record("missing-hardware-lane")

    def test_stage_deliverable_lookup_matches_foundation_projection(self) -> None:
        deliverable = hala_graph_stage_deliverable("graph_table_contract_bundle")
        record = hala_graph_stage_deliverable_workspace_record(deliverable.deliverable_id)
        records = hala_graph_stage_deliverable_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_stage_deliverable"
        )

        self.assertEqual(
            deliverable,
            next(
                item
                for item in hala_graph_stage_deliverables()
                if item.deliverable_id == "graph_table_contract_bundle"
            ),
        )
        self.assertEqual(deliverable.category, "format")
        self.assertEqual(
            deliverable.asset_path,
            "rsrc/hala-graph/assets/graph_table_contracts.json",
        )
        self.assertEqual(record, deliverable.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_stage_deliverable")
        self.assertEqual(
            {item["payload"]["deliverable_id"] for item in records},
            {item.deliverable_id for item in hala_graph_stage_deliverables() if item.public},
        )
        self.assertEqual(
            {item["payload"]["deliverable_id"] for item in builtin_records},
            {item.deliverable_id for item in hala_graph_stage_deliverables() if item.public},
        )

        with self.assertRaises(KeyError):
            hala_graph_stage_deliverable("missing-deliverable")

        with self.assertRaises(KeyError):
            hala_graph_stage_deliverable_workspace_record("missing-deliverable")

    def test_public_sample_workspace_record_helpers_match_package_projection(self) -> None:
        bundle = hala_graph_public_sample_bundle()
        sample = hala_graph_public_sample_package("transport_replay_chain_public_sample")
        workflow_samples = hala_graph_public_sample_packages_for_workflow(
            "path_and_flow_problem_solving"
        )
        object_samples = hala_graph_public_sample_packages_for_object(
            "graph-warehouse-transport-replayed-v1"
        )
        record = hala_graph_public_sample_package_workspace_record(sample.sample_id)
        records = hala_graph_public_sample_package_workspace_records()

        self.assertEqual(bundle.bundle_id, "graph_public_samples_v1")
        self.assertEqual(bundle.deliverable_id, "graph_public_sample_bundle")
        self.assertEqual(bundle.samples, hala_graph_public_sample_packages())
        self.assertEqual(
            tuple(item.sample_id for item in bundle.samples),
            (
                "knowledge_graph_public_sample",
                "transport_replay_chain_public_sample",
                "community_report_public_sample",
            ),
        )
        self.assertEqual(
            bundle.integration_targets,
            ("desktop_shell.workspace", "task_scheduler", "project_space"),
        )
        self.assertEqual(
            tuple(item.sample_id for item in workflow_samples),
            ("transport_replay_chain_public_sample",),
        )
        self.assertEqual(
            tuple(item.sample_id for item in object_samples),
            ("transport_replay_chain_public_sample",),
        )
        self.assertEqual(
            hala_graph_public_sample_packages_for_workflow("missing-workflow"),
            (),
        )
        self.assertEqual(
            hala_graph_public_sample_packages_for_object("missing-object"),
            (),
        )
        self.assertEqual(record, sample.to_workspace_record())
        self.assertEqual(record["artifact_family"], "graph")
        self.assertEqual(record["artifact_kind"], "graph_public_sample_package")
        self.assertEqual(record["payload"]["sample_id"], sample.sample_id)
        self.assertEqual(
            {item["payload"]["sample_id"] for item in records},
            {item.sample_id for item in hala_graph_public_sample_packages()},
        )

        with self.assertRaises(KeyError):
            hala_graph_public_sample_package_workspace_record("missing-public-sample")

    def test_formal_object_helpers_project_public_objects_into_workspace_records(self) -> None:
        formal_object = hala_graph_formal_object("graph-warehouse-transport-base-v1")
        record = hala_graph_formal_object_workspace_record(formal_object.object_id)
        records = hala_graph_formal_object_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_formal_object"
        )

        self.assertEqual(
            formal_object,
            next(
                item
                for item in hala_graph_formal_objects()
                if item.object_id == "graph-warehouse-transport-base-v1"
            ),
        )
        self.assertEqual(formal_object.artifact_kind, "graph_object_warehouse")
        self.assertEqual(record, formal_object.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_formal_object")
        self.assertEqual(
            {item["payload"]["object_id"] for item in records},
            {item.object_id for item in hala_graph_formal_objects()},
        )
        self.assertEqual(
            {item["payload"]["object_id"] for item in builtin_records},
            {item.object_id for item in hala_graph_formal_objects()},
        )

        with self.assertRaises(KeyError):
            hala_graph_formal_object("missing-formal-object")

        with self.assertRaises(KeyError):
            hala_graph_formal_object_workspace_record("missing-formal-object")

    def test_stage_checklist_helpers_project_items_into_workspace_records(self) -> None:
        checklist_item = hala_graph_stage_checklist()[0]
        record = hala_graph_stage_checklist_workspace_record(checklist_item.checklist_id)
        records = hala_graph_stage_checklist_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_stage_checklist_item"
        )

        self.assertEqual(
            hala_graph_stage_checklist_item(checklist_item.checklist_id),
            checklist_item,
        )
        self.assertEqual(record, checklist_item.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_stage_checklist_item")
        self.assertEqual(
            {item["payload"]["checklist_id"] for item in records},
            {item.checklist_id for item in hala_graph_stage_checklist()},
        )
        self.assertEqual(
            {item["payload"]["checklist_id"] for item in builtin_records},
            {item.checklist_id for item in hala_graph_stage_checklist()},
        )

        with self.assertRaises(KeyError):
            hala_graph_stage_checklist_item("missing-stage-checklist-item")

        with self.assertRaises(KeyError):
            hala_graph_stage_checklist_workspace_record("missing-stage-checklist-item")

    def test_workspace_route_helpers_project_public_routes_into_workspace_records(self) -> None:
        route = hala_graph_workspace_route("graph_task_scheduler_route")
        target_routes = hala_graph_workspace_routes_for_target("task_scheduler")
        object_routes = hala_graph_workspace_routes_for_object(
            "path-task-transport-replayed-v1"
        )
        workflow_routes = hala_graph_workspace_routes_for_workflow(
            "path_and_flow_problem_solving"
        )
        record = hala_graph_workspace_route_workspace_record(route.route_id)
        records = hala_graph_workspace_route_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_workspace_route"
        )

        self.assertEqual(route.target, "task_scheduler")
        self.assertEqual(route.scheduler_lane, "graph.foundation.scheduler")
        self.assertTrue(route.public)
        self.assertIn(route, target_routes)
        self.assertIn(route, object_routes)
        self.assertIn(route, workflow_routes)
        self.assertEqual(record, route.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_workspace_route")
        self.assertEqual(record["payload"]["route_id"], route.route_id)
        self.assertEqual(record["payload"]["target"], route.target)
        self.assertIn(record, records)
        self.assertEqual(
            {item["payload"]["route_id"] for item in records},
            {
                item.route_id
                for item in hala_graph_workspace_entry_routes()
                if item.public
            },
        )
        self.assertEqual(
            {item["payload"]["route_id"] for item in builtin_records},
            {
                item.route_id
                for item in hala_graph_workspace_entry_routes()
                if item.public
            },
        )

        with self.assertRaises(KeyError):
            hala_graph_workspace_route_workspace_record("missing-route")

    def test_formal_asset_return_path_helpers_project_returns_into_workspace_records(
        self,
    ) -> None:
        return_path = hala_graph_formal_asset_return_path("transport_path_task_return")
        target_path = hala_graph_formal_asset_return_path_for_target_object(
            "path-task-transport-replayed-v1"
        )
        source_paths = hala_graph_formal_asset_return_paths_for_source_object(
            "graph-warehouse-transport-replayed-v1"
        )
        workflow_paths = hala_graph_formal_asset_return_paths_for_workflow(
            "path_and_flow_problem_solving"
        )
        record = hala_graph_formal_asset_return_path_workspace_record(return_path.return_id)
        records = hala_graph_formal_asset_return_path_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_formal_asset_return_path"
        )

        self.assertEqual(target_path, return_path)
        self.assertEqual(return_path.workflow_lane, "path_and_flow_problem_solving")
        self.assertEqual(
            {
                item.return_id
                for item in source_paths
            },
            {
                "transport_path_task_return",
                "transport_flow_benchmark_return",
            },
        )
        self.assertEqual(
            {item.return_id for item in workflow_paths},
            {
                "transport_path_task_return",
                "transport_flow_benchmark_return",
            },
        )
        self.assertEqual(record, return_path.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_formal_asset_return_path")
        self.assertEqual(record["payload"]["return_id"], return_path.return_id)
        self.assertEqual(record["payload"]["target_object_id"], return_path.target_object_id)
        self.assertIn(record, records)
        self.assertEqual(
            {item["payload"]["return_id"] for item in records},
            {item.return_id for item in hala_graph_formal_asset_return_paths()},
        )
        self.assertEqual(
            {item["payload"]["return_id"] for item in builtin_records},
            {item.return_id for item in hala_graph_formal_asset_return_paths()},
        )

        with self.assertRaises(KeyError):
            hala_graph_formal_asset_return_path_workspace_record("missing-return-path")

    def test_promotion_rule_helpers_project_rules_into_workspace_records(self) -> None:
        rule = hala_graph_promotion_rules()[0]
        record = hala_graph_promotion_rule_workspace_record(rule.capability_id)
        records = hala_graph_promotion_rule_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_promotion_rule"
        )
        first_usable_rules = hala_graph_promotion_rules_for_stage("first_usable_capability")

        self.assertEqual(hala_graph_promotion_rule(rule.capability_id), rule)
        self.assertEqual(record, rule.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_promotion_rule")
        self.assertEqual(
            {item["payload"]["capability_id"] for item in records},
            {item.capability_id for item in hala_graph_promotion_rules()},
        )
        self.assertEqual(
            {item["payload"]["capability_id"] for item in builtin_records},
            {item.capability_id for item in hala_graph_promotion_rules()},
        )
        self.assertEqual(
            {item.capability_id for item in first_usable_rules},
            {"csr_csc_compression", "path_analysis_task_sheet"},
        )
        self.assertTrue(
            all(item.target_stage == "first_usable_capability" for item in first_usable_rules)
        )
        self.assertEqual(
            hala_graph_promotion_rules_for_stage("nonexistent-stage"),
            (),
        )

        with self.assertRaises(KeyError):
            hala_graph_promotion_rule("missing-promotion-rule")

        with self.assertRaises(KeyError):
            hala_graph_promotion_rule_workspace_record("missing-promotion-rule")

    def test_bridge_plan_helpers_project_bridge_exit_contracts(self) -> None:
        bridge_plan = hala_graph_bridge_plans()[0]
        record = hala_graph_bridge_plan_workspace_record(bridge_plan.bridge_id)
        records = hala_graph_bridge_plan_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_bridge_plan"
        )

        self.assertEqual(hala_graph_bridge_plan(bridge_plan.bridge_id), bridge_plan)
        self.assertEqual(record, bridge_plan.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_bridge_plan")
        self.assertEqual(
            {item["payload"]["bridge_id"] for item in records},
            {item.bridge_id for item in hala_graph_bridge_plans()},
        )
        self.assertEqual(
            {item["payload"]["bridge_id"] for item in builtin_records},
            {item.bridge_id for item in hala_graph_bridge_plans()},
        )
        self.assertEqual(
            bridge_plan.exit_condition,
            "mainline assets cover import, replay, path, and community workflows without external bridge dependencies",
        )
        self.assertEqual(bridge_plan.validation_reference, "transport_replay_path_chain")

        with self.assertRaises(KeyError):
            hala_graph_bridge_plan("missing-bridge-plan")

        with self.assertRaises(KeyError):
            hala_graph_bridge_plan_workspace_record("missing-bridge-plan")

    def test_external_bridge_policy_workspace_record_stays_addressable(self) -> None:
        policy = hala_graph_external_bridge_policy()
        record = hala_graph_external_bridge_policy_workspace_record()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_external_bridge_policy"
        )

        self.assertEqual(record, policy.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_external_bridge_policy")
        self.assertEqual(len(builtin_records), 1)
        self.assertEqual(builtin_records[0], record)
        self.assertIn("replacement_plan_required", policy)
        self.assertEqual(
            policy["replacement_plan_required"],
            "External bridge usage must carry an in-repo exit plan before first usable capability promotion.",
        )

    def test_acceptance_result_helpers_project_case_results_into_workspace_records(self) -> None:
        acceptance_result = hala_graph_foundation_acceptance_results()[0]
        record = hala_graph_foundation_acceptance_result_workspace_record(
            acceptance_result.case_id
        )
        records = hala_graph_foundation_acceptance_result_workspace_records()
        builtin_records = tuple(
            item
            for item in hala_graph_builtin_workspace_records()
            if item["artifact_kind"] == "graph_foundation_acceptance_result"
        )

        self.assertEqual(
            hala_graph_foundation_acceptance_result(acceptance_result.case_id),
            acceptance_result,
        )
        self.assertEqual(record, acceptance_result.to_workspace_record())
        self.assertEqual(record["artifact_kind"], "graph_foundation_acceptance_result")
        self.assertEqual(
            {item["payload"]["case_id"] for item in records},
            {item.case_id for item in hala_graph_foundation_acceptance_results()},
        )
        self.assertEqual(
            {item["payload"]["case_id"] for item in builtin_records},
            {item.case_id for item in hala_graph_foundation_acceptance_results()},
        )

        with self.assertRaises(KeyError):
            hala_graph_foundation_acceptance_result("missing-acceptance-result")

        with self.assertRaises(KeyError):
            hala_graph_foundation_acceptance_result_workspace_record("missing-acceptance-result")

    def test_transport_replay_chain_contract_keeps_replayed_assets_in_sync(self) -> None:
        transport_base = hala_graph_load_builtin_warehouse(
            "graph-warehouse-transport-base-v1"
        )
        transport_replay = hala_graph_load_builtin_replay_set(
            "dynamic-replay-transport-v1"
        )
        transport_replayed = hala_graph_load_builtin_warehouse(
            "graph-warehouse-transport-replayed-v1"
        )
        path_task = hala_graph_load_builtin_path_task("path-task-transport-replayed-v1")
        materialized = transport_replay.apply(transport_base)
        replay_compare = materialized.compare(transport_replayed)
        table_contracts = hala_graph_table_contracts_for_warehouse(
            transport_replayed.metadata.object_id
        )

        self.assertEqual(transport_replay.base_object_id, transport_base.metadata.object_id)
        self.assertEqual(
            transport_replay.result_metadata.object_id,
            transport_replayed.metadata.object_id,
        )
        self.assertEqual(materialized.metadata.object_id, transport_replayed.metadata.object_id)
        self.assertEqual(
            materialized.formal_asset_path,
            f"generated://{transport_replayed.metadata.object_id}",
        )
        self.assertEqual(materialized.version_trace[-1].stage, "replay_applied")
        self.assertEqual(
            materialized.version_trace[-1].input_object_id,
            transport_base.metadata.object_id,
        )
        self.assertEqual(
            materialized.version_trace[-1].output_object_id,
            transport_replayed.metadata.object_id,
        )
        self.assertEqual(materialized.diagnostics[-1].code, "HALA_GRAPH_REPLAY_APPLIED")
        self.assertTrue(replay_compare.same_direction)
        self.assertTrue(replay_compare.same_node_count)
        self.assertTrue(replay_compare.same_edge_count)
        self.assertAlmostEqual(replay_compare.weight_l1_delta, 0.0)
        self.assertEqual(replay_compare.fingerprint_lhs, replay_compare.fingerprint_rhs)
        self.assertEqual(path_task.source_object_id, transport_replayed.metadata.object_id)
        self.assertEqual(path_task.source_nodes, (0, 1))
        self.assertEqual(path_task.target_node, 4)
        self.assertAlmostEqual(path_task.distance_by_node[4], 6.0)
        self.assertEqual(path_task.parent_by_node[4], 0)
        self.assertEqual(path_task.path_nodes(), (0, 4))
        self.assertEqual(
            path_task.execution_chain,
            (
                "warehouse_loaded",
                "replay_applied",
                "csr_csc_ready",
                "multi_source_dijkstra_completed",
            ),
        )
        self.assertEqual(
            {contract.contract_id for contract in table_contracts},
            {
                "transport_graph_node_table_parquet",
                "transport_graph_edge_table_parquet",
            },
        )
        self.assertTrue(
            all(contract.storage_format == "parquet" for contract in table_contracts)
        )
        self.assertTrue(
            all(
                transport_replayed.metadata.object_id in contract.object_ids
                for contract in table_contracts
            )
        )

    def test_transport_table_rows_roundtrip_preserves_contract_shape(self) -> None:
        transport_replayed = hala_graph_load_builtin_warehouse(
            "graph-warehouse-transport-replayed-v1"
        )
        node_rows = transport_replayed.to_node_table_rows()
        edge_rows = transport_replayed.to_edge_table_rows()
        exported_node_rows = hala_graph_warehouse_table_rows(
            transport_replayed.metadata.object_id,
            "node_table",
        )
        exported_edge_rows = hala_graph_warehouse_table_rows(
            transport_replayed.metadata.object_id,
            "edge_table",
        )
        exported_bundle = hala_graph_warehouse_table_row_bundle(
            transport_replayed.metadata.object_id,
        )
        node_contract = hala_graph_table_contract_for_warehouse(
            transport_replayed.metadata.object_id,
            "node_table",
        )
        edge_contract = hala_graph_table_contract_for_warehouse(
            transport_replayed.metadata.object_id,
            "edge_table",
        )
        roundtrip = transport_replayed.from_table_rows(
            node_rows,
            edge_rows,
            template=transport_replayed,
        )
        public_roundtrip = hala_graph_warehouse_from_table_rows(
            transport_replayed.metadata.object_id,
            exported_bundle["node_table"],
            exported_bundle["edge_table"],
        )
        table_compare = roundtrip.compare(transport_replayed)
        public_table_compare = public_roundtrip.compare(transport_replayed)

        self.assertEqual(tuple(node_rows[0].keys()), ("node_id", "active", "label", "zone"))
        self.assertEqual(
            tuple(edge_rows[0].keys()),
            (
                "src",
                "dst",
                "weight",
                "active",
                "time_begin",
                "time_end",
                "road_type",
                "speed_limit",
                "travel_time",
            ),
        )
        self.assertEqual(exported_node_rows, node_rows)
        self.assertEqual(exported_edge_rows, edge_rows)
        self.assertEqual(exported_bundle["node_table"], node_rows)
        self.assertEqual(exported_bundle["edge_table"], edge_rows)
        self.assertEqual(
            hala_graph_table_contract_columns(node_contract.contract_id),
            tuple(node_rows[0].keys()),
        )
        self.assertEqual(
            hala_graph_table_contract_columns(edge_contract.contract_id),
            tuple(edge_rows[0].keys()),
        )
        self.assertEqual(
            set(node_rows[0]).difference({"node_id", "active"}),
            {field.name for field in node_contract.fields},
        )
        self.assertEqual(
            set(edge_rows[0]).difference(
                {"src", "dst", "weight", "active", "time_begin", "time_end"}
            ),
            {field.name for field in edge_contract.fields},
        )
        self.assertIsInstance(edge_rows[0]["weight"], float)
        self.assertIsInstance(edge_rows[0]["active"], bool)
        self.assertIsInstance(edge_rows[0]["time_begin"], int)
        self.assertEqual(roundtrip.metadata.source_format, "edge_table")
        self.assertEqual(roundtrip.version_trace[-1].stage, "edge_table_imported")
        self.assertEqual(roundtrip.diagnostics[-1].code, "HALA_GRAPH_INTEROP_IMPORT_READY")
        self.assertTrue(table_compare.same_direction)
        self.assertTrue(table_compare.same_node_count)
        self.assertTrue(table_compare.same_edge_count)
        self.assertAlmostEqual(table_compare.weight_l1_delta, 0.0)
        self.assertEqual(table_compare.fingerprint_lhs, table_compare.fingerprint_rhs)
        self.assertTrue(public_table_compare.same_direction)
        self.assertTrue(public_table_compare.same_node_count)
        self.assertTrue(public_table_compare.same_edge_count)
        self.assertAlmostEqual(public_table_compare.weight_l1_delta, 0.0)
        self.assertEqual(
            public_table_compare.fingerprint_lhs,
            public_table_compare.fingerprint_rhs,
        )

    def test_knowledge_table_rows_import_coerces_string_values_back_to_frozen_types(
        self,
    ) -> None:
        knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")
        node_rows = tuple(
            {
                **row,
                "active": "true" if row["active"] else "false",
                "importance": format(row["importance"], ".2f"),
            }
            for row in knowledge.to_node_table_rows()
        )
        edge_rows = tuple(
            {
                **row,
                "weight": format(row["weight"], ".2f"),
                "active": "1" if row["active"] else "0",
                "time_begin": str(row["time_begin"]),
                "time_end": str(row["time_end"]),
                "confidence": format(row["confidence"], ".2f"),
                "strength": format(row["strength"], ".2f"),
            }
            for row in knowledge.to_edge_table_rows()
        )
        roundtrip = knowledge.from_table_rows(
            node_rows,
            edge_rows,
            template=knowledge,
        )
        table_compare = roundtrip.compare(knowledge)

        self.assertIsInstance(roundtrip.nodes[0].active, bool)
        self.assertIsInstance(roundtrip.nodes[0].attributes["importance"], float)
        self.assertIsInstance(roundtrip.edges[0].weight, float)
        self.assertIsInstance(roundtrip.edges[0].attributes["confidence"], float)
        self.assertIsInstance(roundtrip.edges[0].attributes["strength"], float)
        self.assertTrue(table_compare.same_direction)
        self.assertTrue(table_compare.same_node_count)
        self.assertTrue(table_compare.same_edge_count)
        self.assertAlmostEqual(table_compare.weight_l1_delta, 0.0)
        self.assertEqual(table_compare.fingerprint_lhs, table_compare.fingerprint_rhs)

    def test_transport_csr_binary_roundtrip_locks_sparse_descriptor_contract(self) -> None:
        transport_replayed = hala_graph_load_builtin_warehouse(
            "graph-warehouse-transport-replayed-v1"
        )
        descriptor = transport_replayed.compression_descriptor()
        roundtrip = GraphObjectWarehouse.from_csr_binary(
            transport_replayed.to_csr_binary(),
            template=transport_replayed,
        )
        roundtrip_descriptor = roundtrip.compression_descriptor()
        compare = roundtrip.compare(transport_replayed)

        self.assertEqual(descriptor.node_order, (0, 1, 2, 3, 4))
        self.assertEqual(descriptor.active_edge_count, 6)
        self.assertEqual(descriptor.slot_count, 12)
        self.assertEqual(descriptor.csr_indptr, (0, 3, 5, 8, 10, 12))
        self.assertEqual(descriptor.csr_indices, (1, 4, 2, 0, 2, 1, 3, 0, 2, 4, 3, 0))
        self.assertEqual(
            descriptor.csr_weights,
            (4.0, 6.0, 5.0, 4.0, 3.0, 3.0, 2.0, 5.0, 2.0, 2.0, 2.0, 6.0),
        )
        self.assertEqual(descriptor.csc_indptr, (0, 3, 5, 8, 10, 12))
        self.assertEqual(descriptor.csc_indices, (1, 4, 2, 0, 2, 1, 3, 0, 2, 4, 3, 0))
        self.assertEqual(
            descriptor.csc_weights,
            (4.0, 6.0, 5.0, 4.0, 3.0, 3.0, 2.0, 5.0, 2.0, 2.0, 2.0, 6.0),
        )
        self.assertEqual(descriptor.storage_bytes, 480)
        self.assertEqual(descriptor.exportable_formats, transport_replayed.exportable_formats)
        self.assertEqual(descriptor.diagnostics[-1].code, "HALA_GRAPH_CSR_CSC_READY")
        self.assertAlmostEqual(descriptor.compression_ratio, 0.4166666666666667)
        self.assertAlmostEqual(descriptor.bytes_per_active_edge, 80.0)
        self.assertEqual(roundtrip_descriptor, descriptor)
        self.assertEqual(roundtrip.metadata.source_format, "csr_binary")
        self.assertEqual(roundtrip.metadata.stage, "imported")
        self.assertEqual(roundtrip.metadata.producer, "hala_graph.csr_binary_import")
        self.assertEqual(roundtrip.metadata.object_id, transport_replayed.metadata.object_id)
        self.assertEqual(roundtrip.version_trace[-1].stage, "csr_binary_imported")
        self.assertEqual(roundtrip.version_trace[-1].input_object_id, descriptor.object_id)
        self.assertEqual(roundtrip.version_trace[-1].output_object_id, descriptor.object_id)
        self.assertEqual(roundtrip.diagnostics[-1].code, "HALA_GRAPH_BINARY_IMPORT_READY")
        self.assertEqual(roundtrip.diagnostics[-1].context["source_format"], "csr_binary")
        self.assertEqual(roundtrip.diagnostics[-1].context["edge_count"], 7)
        self.assertTrue(compare.same_direction)
        self.assertTrue(compare.same_node_count)
        self.assertTrue(compare.same_edge_count)
        self.assertAlmostEqual(compare.weight_l1_delta, 0.0)
        self.assertAlmostEqual(compare.compression_ratio_delta, 0.0)
        self.assertEqual(compare.fingerprint_lhs, compare.fingerprint_rhs)

    def test_knowledge_csc_binary_roundtrip_locks_sparse_descriptor_contract(self) -> None:
        knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")
        descriptor = knowledge.compression_descriptor()
        roundtrip = GraphObjectWarehouse.from_csc_binary(
            knowledge.to_csc_binary(),
            template=knowledge,
        )
        roundtrip_descriptor = roundtrip.compression_descriptor()
        compare = roundtrip.compare(knowledge)

        self.assertEqual(descriptor.node_order, (0, 1, 2, 3, 4, 5))
        self.assertEqual(descriptor.active_edge_count, 7)
        self.assertEqual(descriptor.slot_count, 7)
        self.assertEqual(descriptor.csr_indptr, (0, 2, 3, 5, 6, 7, 7))
        self.assertEqual(descriptor.csr_indices, (1, 2, 5, 3, 4, 4, 5))
        self.assertEqual(descriptor.csr_weights, (1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0))
        self.assertEqual(descriptor.csc_indptr, (0, 0, 1, 2, 3, 5, 7))
        self.assertEqual(descriptor.csc_indices, (0, 0, 2, 3, 2, 1, 4))
        self.assertEqual(descriptor.csc_weights, (1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0))
        self.assertEqual(descriptor.storage_bytes, 336)
        self.assertEqual(descriptor.exportable_formats, knowledge.exportable_formats)
        self.assertEqual(descriptor.diagnostics[-1].code, "HALA_GRAPH_CSR_CSC_READY")
        self.assertAlmostEqual(descriptor.compression_ratio, 0.8571428571428571)
        self.assertAlmostEqual(descriptor.bytes_per_active_edge, 48.0)
        self.assertEqual(roundtrip_descriptor, descriptor)
        self.assertEqual(roundtrip.metadata.source_format, "csc_binary")
        self.assertEqual(roundtrip.metadata.stage, "imported")
        self.assertEqual(roundtrip.metadata.producer, "hala_graph.csc_binary_import")
        self.assertEqual(roundtrip.metadata.object_id, knowledge.metadata.object_id)
        self.assertEqual(roundtrip.version_trace[-1].stage, "csc_binary_imported")
        self.assertEqual(roundtrip.version_trace[-1].input_object_id, descriptor.object_id)
        self.assertEqual(roundtrip.version_trace[-1].output_object_id, descriptor.object_id)
        self.assertEqual(roundtrip.diagnostics[-1].code, "HALA_GRAPH_BINARY_IMPORT_READY")
        self.assertEqual(roundtrip.diagnostics[-1].context["source_format"], "csc_binary")
        self.assertEqual(roundtrip.diagnostics[-1].context["edge_count"], 7)
        self.assertTrue(compare.same_direction)
        self.assertTrue(compare.same_node_count)
        self.assertTrue(compare.same_edge_count)
        self.assertAlmostEqual(compare.weight_l1_delta, 0.0)
        self.assertAlmostEqual(compare.compression_ratio_delta, 0.0)
        self.assertEqual(compare.fingerprint_lhs, compare.fingerprint_rhs)

    def test_binary_roundtrip_rejects_format_mismatch_and_trailing_bytes(self) -> None:
        transport_replayed = hala_graph_load_builtin_warehouse(
            "graph-warehouse-transport-replayed-v1"
        )
        knowledge = hala_graph_load_builtin_warehouse("graph-warehouse-knowledge-v1")

        with self.assertRaisesRegex(ValueError, "incompatible version or format"):
            GraphObjectWarehouse.from_csr_binary(knowledge.to_csc_binary())

        with self.assertRaisesRegex(ValueError, "trailing bytes"):
            GraphObjectWarehouse.from_csr_binary(
                transport_replayed.to_csr_binary() + b"\x00",
                template=transport_replayed,
            )

    def test_freeze_and_first_usable_reports_keep_transport_chain_green(self) -> None:
        freeze_report = hala_graph_freeze_readiness_report()
        first_usable_report = hala_graph_first_usable_readiness_report()
        gates = {
            gate.capability_id: gate for gate in hala_graph_first_usable_promotion_gates()
        }
        replayed_compare = hala_graph_compare_builtin_warehouses(
            "graph-warehouse-transport-replayed-v1",
            "graph-warehouse-transport-replayed-v1",
        )

        self.assertTrue(freeze_report.ready)
        self.assertTrue(freeze_report.acceptance_all_passed)
        self.assertEqual(freeze_report.missing_delivery_categories, ())
        self.assertEqual(
            freeze_report.pending_first_usable_promotion_ids,
            ("csr_csc_compression", "path_analysis_task_sheet"),
        )
        self.assertTrue(first_usable_report.ready)
        self.assertEqual(first_usable_report.status, "ready")
        self.assertEqual(
            first_usable_report.pending_promotion_ids,
            ("csr_csc_compression", "path_analysis_task_sheet"),
        )
        self.assertEqual(first_usable_report.blocking_bridge_ids, ())
        self.assertEqual(first_usable_report.missing_delivery_categories, ())
        self.assertTrue(replayed_compare.same_direction)
        self.assertTrue(replayed_compare.same_node_count)
        self.assertTrue(replayed_compare.same_edge_count)
        self.assertAlmostEqual(replayed_compare.weight_l1_delta, 0.0)
        self.assertEqual(replayed_compare.fingerprint_lhs, replayed_compare.fingerprint_rhs)

        csr_gate = gates["csr_csc_compression"]
        path_gate = gates["path_analysis_task_sheet"]
        self.assertTrue(csr_gate.ready)
        self.assertEqual(csr_gate.status, "ready")
        self.assertGreaterEqual(csr_gate.metrics["projected_compression_ratio"], 2.5)
        self.assertEqual(csr_gate.metrics["interop_graphml_ready"], 1.0)
        self.assertEqual(csr_gate.metrics["interop_gexf_ready"], 1.0)
        self.assertEqual(csr_gate.metrics["interop_csr_binary_ready"], 1.0)
        self.assertEqual(csr_gate.metrics["interop_csc_binary_ready"], 1.0)
        self.assertEqual(csr_gate.metrics["flow_benchmark_ready"], 1.0)
        self.assertEqual(csr_gate.metrics["diagnostic_trace_completeness"], 1.0)
        self.assertEqual(csr_gate.metrics["version_trace_required"], 1.0)
        self.assertTrue(path_gate.ready)
        self.assertEqual(path_gate.status, "ready")
        self.assertEqual(path_gate.metrics["stable_counter_ready"], 1.0)
        self.assertEqual(path_gate.metrics["execution_chain_ready"], 1.0)
        self.assertEqual(path_gate.metrics["target_distance_ready"], 1.0)
        self.assertEqual(path_gate.metrics["table_contract_ready"], 1.0)
        self.assertEqual(path_gate.metrics["diagnostic_trace_completeness"], 1.0)
        self.assertEqual(path_gate.metrics["version_trace_required"], 1.0)

    def test_first_usable_single_record_helpers_expose_promotion_boundary(self) -> None:
        records = hala_graph_first_usable_workspace_records()
        freeze_record = hala_graph_freeze_readiness_workspace_record()
        readiness_record = hala_graph_first_usable_readiness_workspace_record()
        csr_gate = hala_graph_first_usable_promotion_gate("csr_csc_compression")
        csr_record = hala_graph_first_usable_promotion_gate_workspace_record(
            "csr_csc_compression"
        )
        path_record = hala_graph_first_usable_promotion_gate_workspace_record(
            "path_analysis_task_sheet"
        )

        self.assertEqual(records[0], freeze_record)
        self.assertEqual(records[1], readiness_record)
        self.assertIn(csr_record, records)
        self.assertIn(path_record, records)
        self.assertEqual(freeze_record["artifact_kind"], "graph_freeze_readiness_report")
        self.assertEqual(
            readiness_record["artifact_kind"],
            "graph_first_usable_readiness_report",
        )
        self.assertEqual(csr_record, csr_gate.to_workspace_record())
        self.assertEqual(csr_record["artifact_kind"], "graph_first_usable_promotion_gate")
        self.assertEqual(csr_record["payload"]["capability_id"], "csr_csc_compression")
        self.assertEqual(csr_record["payload"]["target_stage"], "first_usable_capability")
        self.assertTrue(csr_record["payload"]["ready"])

        with self.assertRaises(KeyError):
            hala_graph_first_usable_promotion_gate("missing-capability")


if __name__ == "__main__":
    unittest.main()
