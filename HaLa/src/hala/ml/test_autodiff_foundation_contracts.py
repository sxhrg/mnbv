from dataclasses import replace
from pathlib import Path
from unittest import mock
import unittest
from tempfile import TemporaryDirectory

import numpy as np

from hala.ml import (
    AutodiffWorkspaceRoute,
    AutodiffFormalObjectAsset,
    hala_ml_autodiff_acceptance_cases,
    hala_ml_autodiff_acceptance_gates,
    HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
    HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
    HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET,
    HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
    HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
    HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
    hala_ml_autodiff_acceptance_case_find,
    hala_ml_autodiff_acceptance_evaluation,
    hala_ml_autodiff_acceptance_gate_find,
    hala_ml_autodiff_acceptance_sample_packet,
    hala_ml_autodiff_acceptance_sample_packets,
    hala_ml_autodiff_asset_consistency_report,
    hala_ml_autodiff_asset_json,
    hala_ml_autodiff_asset_pack_find,
    hala_ml_autodiff_asset_packs,
    hala_ml_autodiff_capability_contracts,
    hala_ml_autodiff_external_bridge_plan,
    hala_ml_autodiff_formal_object_find,
    hala_ml_autodiff_formal_object_asset,
    hala_ml_autodiff_formal_object_assets,
    hala_ml_autodiff_formal_objects,
    hala_ml_autodiff_internal_validation_capabilities,
    hala_ml_autodiff_public_capabilities,
    hala_ml_autodiff_refresh_assets,
    hala_ml_autodiff_hardware_lane_promotions,
    hala_ml_autodiff_hardware_lane_promotion_find,
    hala_ml_autodiff_hardware_promotion_evaluation,
    hala_ml_autodiff_integration_entries,
    hala_ml_autodiff_integration_entry_find,
    hala_ml_autodiff_linear_reg_fit,
    hala_ml_autodiff_binary_logistic_reg_fit,
    hala_ml_autodiff_multiclass_logistic_reg_fit,
    hala_ml_autodiff_promotion_rule_find,
    hala_ml_autodiff_promotion_rules,
    hala_ml_autodiff_relationship_contract_find,
    hala_ml_autodiff_relationship_contracts,
    hala_ml_autodiff_role_contract_find,
    hala_ml_autodiff_role_contracts,
    hala_ml_autodiff_runtime_alignment,
    hala_ml_autodiff_shared_foundation_alignment,
    hala_ml_autodiff_shared_foundation_reuse_point_find,
    hala_ml_autodiff_shared_foundation_reuse_points,
    hala_ml_autodiff_template_asset_find,
    hala_ml_autodiff_template_assets,
    hala_ml_autodiff_training_sample_packet,
    hala_ml_autodiff_workflow_contract_find,
    hala_ml_autodiff_workflow_contracts,
    hala_ml_autodiff_workspace_entry,
    hala_ml_autodiff_workspace_route_find,
    hala_ml_autodiff_workspace_routes,
)
from hala.ml import autodiff as _autodiff_module


class AutodiffFoundationContractTests(unittest.TestCase):
    def _assert_fit_report_formal_contract(
        self,
        report,
        *,
        parameter_name: str,
        graph_id: str,
        tensor_shape: tuple[int, ...],
        backend: str,
    ) -> None:
        self.assertEqual(report.status, 0)
        self.assertEqual(report.status_name, _autodiff_module._autodiff_status_name(0))
        self.assertEqual(report.backend, backend)
        self.assertGreater(report.epochs_completed, 0)
        self.assertLessEqual(report.best_loss, report.initial_loss)
        self.assertLessEqual(report.best_loss, report.final_loss + 1.0e-12)

        gradient_object = report.final_gradient_object
        self.assertEqual(gradient_object.parameter_name, parameter_name)
        self.assertEqual(gradient_object.tensor_shape, tensor_shape)
        self.assertGreaterEqual(gradient_object.l2_norm, 0.0)
        self.assertGreaterEqual(gradient_object.max_abs, 0.0)
        self.assertEqual(
            gradient_object.workspace_targets,
            _autodiff_module.hala_ml_autodiff_integration_targets(),
        )

        trace = report.final_backpropagation_trace
        self.assertEqual(trace.graph_id, graph_id)
        self.assertGreater(trace.visit_count, 0)
        self.assertGreater(trace.max_depth, 0)
        self.assertTrue(trace.operations)
        self.assertEqual(
            trace.workspace_targets,
            _autodiff_module.hala_ml_autodiff_integration_targets(),
        )

        derivative_report = report.final_derivative_consistency_report
        self.assertEqual(derivative_report.graph_id, graph_id)
        self.assertGreater(derivative_report.checked_entries, 0)
        self.assertEqual(derivative_report.failed_entries, 0)
        self.assertTrue(derivative_report.passed)
        self.assertLessEqual(
            derivative_report.max_abs_error,
            derivative_report.tolerance_abs,
        )
        self.assertLessEqual(
            derivative_report.max_rel_error,
            derivative_report.tolerance_rel,
        )
        self.assertEqual(
            derivative_report.workspace_targets,
            _autodiff_module.hala_ml_autodiff_integration_targets(),
        )

        snapshot = report.final_computation_graph_snapshot
        self.assertEqual(snapshot.graph_id, graph_id)
        self.assertGreater(snapshot.node_count, 0)
        self.assertGreater(snapshot.edge_count, 0)
        self.assertGreater(snapshot.leaf_count, 0)
        self.assertGreater(snapshot.max_depth, 0)
        self.assertIn("leaf", snapshot.op_histogram)
        self.assertEqual(
            snapshot.workspace_targets,
            _autodiff_module.hala_ml_autodiff_integration_targets(),
        )

    def _linear_fit_fixture(self) -> tuple[np.ndarray, np.ndarray, dict[str, float | int | bool]]:
        return (
            np.asarray([[0.0], [1.0], [2.0], [3.0]], dtype=np.float64),
            np.asarray([1.0, 3.0, 5.0, 7.0], dtype=np.float64),
            {
                "learning_rate": 0.05,
                "max_iterations": 1500,
                "tolerance": 1.0e-12,
                "reg_lambda": 0.0,
                "batch_size": 0,
                "random_seed": 42,
                "fit_intercept": True,
            },
        )

    def _binary_logistic_fit_fixture(
        self,
    ) -> tuple[np.ndarray, np.ndarray, dict[str, float | int | bool]]:
        return (
            np.asarray([[-2.0], [-1.0], [1.0], [2.0]], dtype=np.float64),
            np.asarray([0.0, 0.0, 1.0, 1.0], dtype=np.float64),
            {
                "learning_rate": 0.2,
                "max_iterations": 1500,
                "tolerance": 1.0e-12,
                "reg_lambda": 0.0,
                "batch_size": 0,
                "random_seed": 42,
                "fit_intercept": True,
            },
        )

    def _multiclass_logistic_fit_fixture(
        self,
    ) -> tuple[np.ndarray, np.ndarray, dict[str, float | int | bool]]:
        return (
            np.asarray(
                [[1.0], [1.5], [2.0], [5.0], [5.5], [6.0], [9.0], [9.5], [10.0]],
                dtype=np.float64,
            ),
            np.asarray([0, 0, 0, 1, 1, 1, 2, 2, 2], dtype=np.int64),
            {
                "learning_rate": 0.1,
                "max_iterations": 1500,
                "tolerance": 1.0e-12,
                "reg_lambda": 0.0,
                "batch_size": 0,
                "random_seed": 42,
                "fit_intercept": True,
            },
        )

    def test_formal_object_find_returns_frozen_gradient_metadata(self) -> None:
        formal_object = hala_ml_autodiff_formal_object_find("gradient_object")

        assert formal_object is not None
        self.assertEqual(formal_object.object_id, "gradient_object")
        self.assertEqual(formal_object.display_name, "Gradient Object")
        self.assertEqual(formal_object.asset_path, HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET)
        self.assertEqual(formal_object.schema_version, HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION)
        self.assertEqual(formal_object.version_tag, HALA_ML_AUTODIFF_OBJECT_VERSION_TAG)
        self.assertEqual(
            formal_object.required_by_workflows,
            (
                "experiment_object_modeling_and_task_boundary_confirmation",
                "model_selection_and_training_configuration",
            ),
        )

    def test_formal_object_find_returns_frozen_remaining_object_metadata(self) -> None:
        expected_objects = (
            (
                "backpropagation_trace",
                "Backpropagation Trace",
                "packages/gradient_execution_cache_pack/backpropagation_trace.json",
                (
                    "data_ingress_and_sample_asset_loading",
                    "model_selection_and_training_configuration",
                ),
            ),
            (
                "derivative_consistency_report",
                "Derivative Consistency Report",
                "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
                ("model_selection_and_training_configuration",),
            ),
            (
                "computation_graph_snapshot",
                "Computation Graph Snapshot",
                "packages/model_training_result_object_pack/computation_graph_snapshot.json",
                (
                    "experiment_object_modeling_and_task_boundary_confirmation",
                    "data_ingress_and_sample_asset_loading",
                    "model_selection_and_training_configuration",
                ),
            ),
        )

        for object_id, display_name, asset_path, required_workflows in expected_objects:
            with self.subTest(object_id=object_id):
                formal_object = hala_ml_autodiff_formal_object_find(object_id)

                assert formal_object is not None
                self.assertEqual(formal_object.object_id, object_id)
                self.assertEqual(formal_object.display_name, display_name)
                self.assertEqual(formal_object.asset_path, asset_path)
                self.assertEqual(
                    formal_object.schema_version,
                    HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
                )
                self.assertEqual(
                    formal_object.version_tag,
                    HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
                )
                self.assertEqual(formal_object.required_by_workflows, required_workflows)

    def test_acceptance_case_find_returns_frozen_case_metadata(self) -> None:
        case = hala_ml_autodiff_acceptance_case_find("autodiff_teaching_sample")
        sample = hala_ml_autodiff_acceptance_sample_packet("autodiff_teaching_sample")

        assert case is not None
        self.assertEqual(case.case_id, sample.sample_id)
        self.assertEqual(case.workflow_id, sample.workflow_id)
        self.assertEqual(case.asset_path, sample.asset_path)
        self.assertEqual(case.reference_profile, sample.reference_profile)
        self.assertEqual(case.documentation_asset, sample.documentation_asset)
        self.assertTrue(case.public_sample)

    def test_acceptance_cases_return_frozen_sequence(self) -> None:
        cases = hala_ml_autodiff_acceptance_cases()

        self.assertEqual(
            tuple(case.case_id for case in cases),
            (
                "autodiff_experiment_boundary_confirmation",
                "autodiff_data_ingress_sample_loading",
                "autodiff_teaching_sample",
                "computation_graph_execution_graph_reproduction",
            ),
        )
        self.assertTrue(all(case.public_sample for case in cases))
        self.assertEqual(cases[-1].reference_profile, "jax_result_explanation_threshold")

    def test_core_foundation_contract_collections_return_frozen_sequences(self) -> None:
        capability_contracts = hala_ml_autodiff_capability_contracts()
        formal_objects = hala_ml_autodiff_formal_objects()
        workflow_contracts = hala_ml_autodiff_workflow_contracts()
        acceptance_gates = hala_ml_autodiff_acceptance_gates()
        reuse_points = hala_ml_autodiff_shared_foundation_reuse_points()
        relationship_contracts = hala_ml_autodiff_relationship_contracts()
        role_contracts = hala_ml_autodiff_role_contracts()
        hardware_lane_promotions = hala_ml_autodiff_hardware_lane_promotions()

        self.assertEqual(
            tuple(contract.capability_id for contract in capability_contracts),
            (
                "formal_gradient_object",
                "formal_backpropagation_trace",
                "formal_derivative_consistency_report",
                "formal_computation_graph_snapshot",
                "workflow_experiment_object_modeling_and_task_boundary_confirmation",
                "workflow_data_ingress_and_sample_asset_loading",
                "workflow_model_selection_and_training_configuration",
                "workspace_entry",
                "pytorch_workflow_migration_reference",
                "tensorflow_capability_threshold",
                "jax_template_threshold",
                "avx2_tree_and_feature_evaluation",
                "avx512_tensor_small_batch_evaluation",
                "cuda_training_inference_batch_evaluation",
                "external_bridge_exit_plan",
            ),
        )
        self.assertEqual(
            tuple(formal_object.object_id for formal_object in formal_objects),
            (
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
        )
        self.assertEqual(
            tuple(contract.workflow_id for contract in workflow_contracts),
            (
                "experiment_object_modeling_and_task_boundary_confirmation",
                "data_ingress_and_sample_asset_loading",
                "model_selection_and_training_configuration",
            ),
        )
        self.assertEqual(
            tuple(gate.gate_id for gate in acceptance_gates),
            (
                "formal_object_coverage",
                "required_workflow_coverage",
                "derivative_consistency_relative_error",
                "derivative_consistency_absolute_error",
                "frozen_baseline_throughput",
            ),
        )
        self.assertEqual(
            tuple(point.reuse_id for point in reuse_points),
            (
                "shared_runtime_error_model",
                "shared_runtime_diagnostic_tags",
                "shared_memory_allocator_and_object_pool",
                "shared_array_tensor_and_sparse_container",
                "shared_numeric_and_special_function_core",
                "formal_workflow_template_writeback",
                "formal_benchmark_baseline_writeback",
            ),
        )
        self.assertEqual(
            tuple(contract.relation_id for contract in relationship_contracts),
            (
                "shared_runtime_and_error_model",
                "shared_memory_allocator_and_object_pool",
                "shared_array_tensor_sparse_container",
                "shared_numeric_and_special_function_core",
                "workflow_experiment_object_modeling_binding",
                "workflow_data_ingress_binding",
                "workflow_training_configuration_binding",
                "whole_machine_desktop_workspace_binding",
                "whole_machine_task_scheduler_binding",
                "whole_machine_project_engineering_space_binding",
                "pytorch_workflow_reference_boundary",
                "tensorflow_and_jax_threshold_boundary",
            ),
        )
        self.assertEqual(
            tuple(contract.role_id for contract in role_contracts),
            ("ml_algorithm_engineer", "ml_application_researcher"),
        )
        self.assertEqual(
            tuple(promotion.lane_id for promotion in hardware_lane_promotions),
            (
                "avx2_feature_processing_and_tree_batch_path",
                "avx512_tensor_operator_and_small_batch_training_path",
                "cuda_training_and_inference_batch_path",
            ),
        )

    def test_foundation_runtime_query_collections_return_frozen_records(self) -> None:
        self.assertEqual(
            hala_ml_autodiff_public_capabilities(),
            _autodiff_module._AUTODIFF_PUBLIC_CAPABILITIES,
        )
        self.assertEqual(
            hala_ml_autodiff_internal_validation_capabilities(),
            _autodiff_module._AUTODIFF_INTERNAL_VALIDATION_CAPABILITIES,
        )
        self.assertEqual(
            hala_ml_autodiff_runtime_alignment(),
            _autodiff_module._AUTODIFF_RUNTIME_ALIGNMENT,
        )
        self.assertEqual(
            hala_ml_autodiff_shared_foundation_alignment(),
            dict(_autodiff_module._AUTODIFF_SHARED_FOUNDATION_ALIGNMENT),
        )

    def test_foundation_metadata_find_helpers_return_frozen_records(self) -> None:
        pack = hala_ml_autodiff_asset_pack_find("model_training_result_object_pack")
        template = hala_ml_autodiff_template_asset_find("autodiff_teaching_sample")
        entry = hala_ml_autodiff_integration_entry_find(
            "hala.ml.autodiff.scheduler_trace_entry"
        )
        rule = hala_ml_autodiff_promotion_rule_find(
            "cross_module_workspace_scheduler_project_binding"
        )

        assert pack is not None
        assert template is not None
        assert entry is not None
        assert rule is not None
        self.assertEqual(
            pack.formal_objects,
            ("gradient_object", "computation_graph_snapshot"),
        )
        self.assertEqual(template.workflow_id, "model_selection_and_training_configuration")
        self.assertEqual(entry.primary_object_id, "backpropagation_trace")
        self.assertEqual(entry.target_system, "task_scheduler")
        self.assertEqual(rule.capability_id, "workspace_entry")
        self.assertEqual(rule.current_stage.value, "first_usable_capability")
        self.assertEqual(rule.next_stage.value, "cross_module_coordination")

    def test_external_bridge_plan_returns_frozen_metadata(self) -> None:
        plan = hala_ml_autodiff_external_bridge_plan()

        self.assertEqual(plan.bridge_id, "temporary_pytorch_tensor_bridge")
        self.assertFalse(plan.enabled_by_default)
        self.assertEqual(
            plan.temporary_scope,
            ("migration_validation", "template_reference_parity"),
        )
        self.assertEqual(plan.replacement_stage.value, "first_usable_capability")
        self.assertEqual(
            plan.exit_conditions,
            (
                "self_hosted_gradient_object_and_computation_graph_snapshot_are_stable",
                "three_gate_regression_passes_long_term",
                "formal_workflows_no_longer_require_external_tensor_bridge",
            ),
        )
        self.assertEqual(plan.reference_projects, ("PyTorch", "TensorFlow", "JAX"))

    def test_core_foundation_contract_find_helpers_return_frozen_records(self) -> None:
        reuse_point = hala_ml_autodiff_shared_foundation_reuse_point_find(
            "formal_benchmark_baseline_writeback"
        )
        relationship = hala_ml_autodiff_relationship_contract_find(
            "whole_machine_task_scheduler_binding"
        )
        role = hala_ml_autodiff_role_contract_find("ml_application_researcher")
        hardware_promotion = hala_ml_autodiff_hardware_lane_promotion_find(
            "cuda_training_and_inference_batch_path"
        )

        assert reuse_point is not None
        assert relationship is not None
        assert role is not None
        assert hardware_promotion is not None
        self.assertEqual(
            reuse_point.writeback_target,
            "doc02://formal_engineering_assets/tensor_autodiff_benchmark_baselines",
        )
        self.assertEqual(relationship.counterpart, "unified_task_scheduler")
        self.assertEqual(relationship.relation_kind, "whole_machine_integration")
        self.assertEqual(role.display_name, "Machine Learning Application Researcher")
        self.assertEqual(
            hardware_promotion.target_stage.value,
            "performance_closure",
        )
        self.assertEqual(
            hardware_promotion.default_status,
            "validation_only",
        )

    def test_foundation_metadata_find_helpers_return_none_for_unknown_ids(self) -> None:
        self.assertIsNone(hala_ml_autodiff_asset_pack_find("missing_pack"))
        self.assertIsNone(hala_ml_autodiff_template_asset_find("missing_template"))
        self.assertIsNone(hala_ml_autodiff_integration_entry_find("missing_entry"))
        self.assertIsNone(hala_ml_autodiff_promotion_rule_find("missing_rule"))

    def test_core_foundation_contract_find_helpers_return_none_for_unknown_ids(
        self,
    ) -> None:
        self.assertIsNone(
            hala_ml_autodiff_shared_foundation_reuse_point_find("missing_reuse_point")
        )
        self.assertIsNone(
            hala_ml_autodiff_relationship_contract_find("missing_relationship")
        )
        self.assertIsNone(hala_ml_autodiff_role_contract_find("missing_role"))
        self.assertIsNone(
            hala_ml_autodiff_hardware_lane_promotion_find("missing_lane")
        )

    def test_foundation_metadata_queries_are_exported_and_advertised(self) -> None:
        runtime_surface = _autodiff_module.hala_ml_autodiff_surface_packet()
        frozen_surface = _autodiff_module.hala_ml_autodiff_surface_packet(frozen=True)

        self.assertIn(
            "hala_ml_autodiff_shared_foundation_reuse_point_find",
            _autodiff_module.__all__,
        )
        self.assertIn(
            "hala_ml_autodiff_relationship_contract_find",
            _autodiff_module.__all__,
        )
        self.assertIn(
            "hala_ml_autodiff_role_contract_find",
            _autodiff_module.__all__,
        )
        self.assertIn(
            "hala_ml_autodiff_hardware_lane_promotion_find",
            _autodiff_module.__all__,
        )
        self.assertIn("hala_ml_autodiff_public_capabilities", _autodiff_module.__all__)
        self.assertIn(
            "hala_ml_autodiff_internal_validation_capabilities",
            _autodiff_module.__all__,
        )
        self.assertIn("hala_ml_autodiff_runtime_alignment", _autodiff_module.__all__)
        self.assertIn(
            "hala_ml_autodiff_shared_foundation_alignment",
            _autodiff_module.__all__,
        )
        self.assertIn("hala_ml_autodiff_asset_pack_find", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_template_asset_find", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_integration_entry_find", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_promotion_rule_find", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_external_bridge_plan", _autodiff_module.__all__)
        self.assertIn("public_capabilities", runtime_surface.operations)
        self.assertIn("internal_validation_capabilities", runtime_surface.operations)
        self.assertIn("runtime_alignment", runtime_surface.operations)
        self.assertIn("shared_foundation_alignment", runtime_surface.operations)
        self.assertIn("shared_foundation_reuse_point", runtime_surface.operations)
        self.assertIn("relationship_contract", runtime_surface.operations)
        self.assertIn("role_contract", runtime_surface.operations)
        self.assertIn("hardware_lane_promotion", runtime_surface.operations)
        self.assertIn("asset_pack", runtime_surface.operations)
        self.assertIn("template_asset", runtime_surface.operations)
        self.assertIn("integration_entry", runtime_surface.operations)
        self.assertIn("promotion_rule", runtime_surface.operations)
        self.assertIn("external_bridge_plan", runtime_surface.operations)
        self.assertIn("public_capabilities", frozen_surface.operations)
        self.assertIn("internal_validation_capabilities", frozen_surface.operations)
        self.assertIn("runtime_alignment", frozen_surface.operations)
        self.assertIn("shared_foundation_alignment", frozen_surface.operations)
        self.assertIn("shared_foundation_reuse_point", frozen_surface.operations)
        self.assertIn("relationship_contract", frozen_surface.operations)
        self.assertIn("role_contract", frozen_surface.operations)
        self.assertIn("hardware_lane_promotion", frozen_surface.operations)
        self.assertIn("asset_pack", frozen_surface.operations)
        self.assertIn("template_asset", frozen_surface.operations)
        self.assertIn("integration_entry", frozen_surface.operations)
        self.assertIn("promotion_rule", frozen_surface.operations)
        self.assertIn("external_bridge_plan", frozen_surface.operations)

    def test_workflow_contract_find_returns_frozen_workflow_metadata(self) -> None:
        contract = hala_ml_autodiff_workflow_contract_find(
            "model_selection_and_training_configuration"
        )

        assert contract is not None
        self.assertEqual(contract.workflow_id, "model_selection_and_training_configuration")
        self.assertEqual(
            contract.required_objects,
            (
                "gradient_object",
                "backpropagation_trace",
                "derivative_consistency_report",
                "computation_graph_snapshot",
            ),
        )
        self.assertEqual(contract.outputs, contract.required_objects)
        self.assertEqual(contract.runtime_alignment, "runtime.error_model")
        self.assertEqual(contract.reference_profile, "jax_result_explanation_threshold")

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_formal_object_find_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_formal_object_contract_find", None)
        )

        native_object = hala_ml_autodiff_formal_object_find("gradient_object")
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_object = hala_ml_autodiff_formal_object_find("gradient_object")

        self.assertEqual(native_object, python_object)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_workflow_contract_find_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_workflow_contract_find", None)
        )

        native_contract = hala_ml_autodiff_workflow_contract_find(
            "model_selection_and_training_configuration"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_contract = hala_ml_autodiff_workflow_contract_find(
                "model_selection_and_training_configuration"
            )

        self.assertEqual(native_contract, python_contract)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_gate_find_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_acceptance_gate_find", None))

        native_gate = hala_ml_autodiff_acceptance_gate_find(
            "derivative_consistency_relative_error"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_gate = hala_ml_autodiff_acceptance_gate_find(
                "derivative_consistency_relative_error"
            )

        self.assertEqual(native_gate, python_gate)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_case_find_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_acceptance_case_find", None))

        native_case = hala_ml_autodiff_acceptance_case_find("autodiff_teaching_sample")
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_case = hala_ml_autodiff_acceptance_case_find("autodiff_teaching_sample")

        self.assertEqual(native_case, python_case)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_cases_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_acceptance_case_count", None))
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_acceptance_case_get", None))

        native_cases = hala_ml_autodiff_acceptance_cases()
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_cases = hala_ml_autodiff_acceptance_cases()

        self.assertEqual(native_cases, python_cases)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_foundation_metadata_collections_native_bridge_match_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_shared_foundation_reuse_point_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_shared_foundation_reuse_point_get", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_relationship_contract_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_relationship_contract_get", None)
        )
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_role_contract_count", None))
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_role_contract_get", None))
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_hardware_lane_promotion_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_hardware_lane_promotion_get", None)
        )

        native_capability_contracts = hala_ml_autodiff_capability_contracts()
        native_formal_objects = hala_ml_autodiff_formal_objects()
        native_workflows = hala_ml_autodiff_workflow_contracts()
        native_acceptance_gates = hala_ml_autodiff_acceptance_gates()
        native_reuse_points = hala_ml_autodiff_shared_foundation_reuse_points()
        native_relationship_contracts = hala_ml_autodiff_relationship_contracts()
        native_role_contracts = hala_ml_autodiff_role_contracts()
        native_hardware_lane_promotions = hala_ml_autodiff_hardware_lane_promotions()
        native_packs = hala_ml_autodiff_asset_packs()
        native_templates = hala_ml_autodiff_template_assets()
        native_entries = hala_ml_autodiff_integration_entries()
        native_rules = hala_ml_autodiff_promotion_rules()
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_capability_contracts = hala_ml_autodiff_capability_contracts()
            python_formal_objects = hala_ml_autodiff_formal_objects()
            python_workflows = hala_ml_autodiff_workflow_contracts()
            python_acceptance_gates = hala_ml_autodiff_acceptance_gates()
            python_reuse_points = hala_ml_autodiff_shared_foundation_reuse_points()
            python_relationship_contracts = hala_ml_autodiff_relationship_contracts()
            python_role_contracts = hala_ml_autodiff_role_contracts()
            python_hardware_lane_promotions = hala_ml_autodiff_hardware_lane_promotions()
            python_packs = hala_ml_autodiff_asset_packs()
            python_templates = hala_ml_autodiff_template_assets()
            python_entries = hala_ml_autodiff_integration_entries()
            python_rules = hala_ml_autodiff_promotion_rules()

        self.assertEqual(native_capability_contracts, python_capability_contracts)
        self.assertEqual(native_formal_objects, python_formal_objects)
        self.assertEqual(native_workflows, python_workflows)
        self.assertEqual(native_acceptance_gates, python_acceptance_gates)
        self.assertEqual(native_reuse_points, python_reuse_points)
        self.assertEqual(native_relationship_contracts, python_relationship_contracts)
        self.assertEqual(native_role_contracts, python_role_contracts)
        self.assertEqual(native_hardware_lane_promotions, python_hardware_lane_promotions)
        self.assertEqual(native_packs, python_packs)
        self.assertEqual(native_templates, python_templates)
        self.assertEqual(native_entries, python_entries)
        self.assertEqual(native_rules, python_rules)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_foundation_metadata_find_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_asset_pack_find", None))
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_template_asset_find", None))
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_integration_entry_find", None))
        self.assertIsNotNone(getattr(native_lib, "hala_ml_autodiff_promotion_rule_find", None))

        native_pack = hala_ml_autodiff_asset_pack_find("model_training_result_object_pack")
        native_template = hala_ml_autodiff_template_asset_find("autodiff_teaching_sample")
        native_entry = hala_ml_autodiff_integration_entry_find(
            "hala.ml.autodiff.scheduler_trace_entry"
        )
        native_rule = hala_ml_autodiff_promotion_rule_find(
            "cross_module_workspace_scheduler_project_binding"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_pack = hala_ml_autodiff_asset_pack_find("model_training_result_object_pack")
            python_template = hala_ml_autodiff_template_asset_find("autodiff_teaching_sample")
            python_entry = hala_ml_autodiff_integration_entry_find(
                "hala.ml.autodiff.scheduler_trace_entry"
            )
            python_rule = hala_ml_autodiff_promotion_rule_find(
                "cross_module_workspace_scheduler_project_binding"
            )

        self.assertEqual(native_pack, python_pack)
        self.assertEqual(native_template, python_template)
        self.assertEqual(native_entry, python_entry)
        self.assertEqual(native_rule, python_rule)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_external_bridge_plan_native_bridge_matches_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_external_bridge_plan_get", None)
        )

        native_plan = hala_ml_autodiff_external_bridge_plan()
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_plan = hala_ml_autodiff_external_bridge_plan()

        self.assertEqual(native_plan, python_plan)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_foundation_runtime_queries_native_bridge_match_python_contract(self) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_public_capability_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_public_capability_get", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_internal_validation_capability_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_internal_validation_capability_get", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_runtime_alignment_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_runtime_alignment_get", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_shared_foundation_alignment_count", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_shared_foundation_alignment_get", None)
        )

        native_public_capabilities = hala_ml_autodiff_public_capabilities()
        native_internal_validation = hala_ml_autodiff_internal_validation_capabilities()
        native_runtime_alignment = hala_ml_autodiff_runtime_alignment()
        native_shared_alignment = hala_ml_autodiff_shared_foundation_alignment()
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_public_capabilities = hala_ml_autodiff_public_capabilities()
            python_internal_validation = hala_ml_autodiff_internal_validation_capabilities()
            python_runtime_alignment = hala_ml_autodiff_runtime_alignment()
            python_shared_alignment = hala_ml_autodiff_shared_foundation_alignment()

        self.assertEqual(native_public_capabilities, python_public_capabilities)
        self.assertEqual(native_internal_validation, python_internal_validation)
        self.assertEqual(native_runtime_alignment, python_runtime_alignment)
        self.assertEqual(native_shared_alignment, python_shared_alignment)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_core_foundation_contract_find_native_bridge_matches_python_contract(
        self,
    ) -> None:
        native_lib = _autodiff_module._autodiff_native_library()
        self.assertIsNotNone(
            getattr(
                native_lib,
                "hala_ml_autodiff_shared_foundation_reuse_point_find",
                None,
            )
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_relationship_contract_find", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_role_contract_find", None)
        )
        self.assertIsNotNone(
            getattr(native_lib, "hala_ml_autodiff_hardware_lane_promotion_find", None)
        )

        native_reuse_point = hala_ml_autodiff_shared_foundation_reuse_point_find(
            "formal_benchmark_baseline_writeback"
        )
        native_relationship = hala_ml_autodiff_relationship_contract_find(
            "whole_machine_task_scheduler_binding"
        )
        native_role = hala_ml_autodiff_role_contract_find("ml_application_researcher")
        native_hardware_promotion = hala_ml_autodiff_hardware_lane_promotion_find(
            "cuda_training_and_inference_batch_path"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_reuse_point = hala_ml_autodiff_shared_foundation_reuse_point_find(
                "formal_benchmark_baseline_writeback"
            )
            python_relationship = hala_ml_autodiff_relationship_contract_find(
                "whole_machine_task_scheduler_binding"
            )
            python_role = hala_ml_autodiff_role_contract_find(
                "ml_application_researcher"
            )
            python_hardware_promotion = hala_ml_autodiff_hardware_lane_promotion_find(
                "cuda_training_and_inference_batch_path"
            )

        self.assertEqual(native_reuse_point, python_reuse_point)
        self.assertEqual(native_relationship, python_relationship)
        self.assertEqual(native_role, python_role)
        self.assertEqual(native_hardware_promotion, python_hardware_promotion)

    def test_acceptance_metadata_find_returns_none_for_unknown_ids(self) -> None:
        self.assertIsNone(hala_ml_autodiff_formal_object_find("missing_object"))
        self.assertIsNone(hala_ml_autodiff_workflow_contract_find("missing_workflow"))
        self.assertIsNone(hala_ml_autodiff_acceptance_case_find("missing_case"))
        self.assertIsNone(hala_ml_autodiff_acceptance_gate_find("missing_gate"))

    def test_acceptance_sample_packet_lookup_returns_frozen_packet(self) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packet("autodiff_teaching_sample")

        self.assertEqual(sample.sample_id, "autodiff_teaching_sample")
        self.assertEqual(
            sample.asset_path,
            "teaching_samples/autodiff_teaching_sample.json",
        )
        self.assertEqual(sample.workflow_id, "model_selection_and_training_configuration")
        self.assertEqual(sample.reference_profile, "pytorch_workflow_reference")
        self.assertTrue(sample.public)
        self.assertEqual(sample.derivative_consistency_report.failed_entries, 0)
        self.assertEqual(
            sample.documentation_asset,
            "teaching_samples/autodiff_teaching_sample.json",
        )

    def test_acceptance_sample_packet_objects_match_frozen_formal_object_assets(self) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packet("autodiff_teaching_sample")
        payload_assets = {
            "gradient_object": sample.gradient_object.asset_path,
            "backpropagation_trace": sample.backpropagation_trace.asset_path,
            "derivative_consistency_report": sample.derivative_consistency_report.asset_path,
            "computation_graph_snapshot": sample.computation_graph_snapshot.asset_path,
        }

        for object_id, asset_path in payload_assets.items():
            with self.subTest(object_id=object_id):
                formal_object = hala_ml_autodiff_formal_object_find(object_id)

                assert formal_object is not None
                self.assertEqual(asset_path, formal_object.asset_path)

    def test_acceptance_sample_packet_objects_expose_frozen_workspace_targets(self) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packet("autodiff_teaching_sample")
        expected_targets = _autodiff_module.hala_ml_autodiff_integration_targets()

        self.assertEqual(sample.gradient_object.workspace_targets, expected_targets)
        self.assertEqual(sample.backpropagation_trace.workspace_targets, expected_targets)
        self.assertEqual(
            sample.derivative_consistency_report.workspace_targets,
            expected_targets,
        )
        self.assertEqual(sample.computation_graph_snapshot.workspace_targets, expected_targets)

    def test_acceptance_sample_packet_lookup_rejects_unknown_case_id(self) -> None:
        with self.assertRaisesRegex(ValueError, "unknown autodiff acceptance sample case_id"):
            hala_ml_autodiff_acceptance_sample_packet("missing_case")

    def test_acceptance_sample_packet_lookup_and_collection_are_exported_and_advertised(self) -> None:
        runtime_surface = _autodiff_module.hala_ml_autodiff_surface_packet()
        frozen_surface = _autodiff_module.hala_ml_autodiff_surface_packet(frozen=True)

        self.assertIn("hala_ml_autodiff_acceptance_sample_packet", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_acceptance_sample_packets", _autodiff_module.__all__)
        self.assertIn("acceptance_sample_packet", runtime_surface.operations)
        self.assertIn("acceptance_sample_packet", frozen_surface.operations)
        self.assertIn("acceptance_sample_packets", runtime_surface.operations)
        self.assertIn("acceptance_sample_packets", frozen_surface.operations)

    def test_workspace_entry_keeps_public_samples_and_integration_routes_frozen(self) -> None:
        workspace = hala_ml_autodiff_workspace_entry(frozen=True)
        workspace_asset_json = hala_ml_autodiff_asset_json(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET)

        self.assertEqual(
            workspace.entry_id,
            _autodiff_module.HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ID,
        )
        self.assertIsNone(workspace.selected_case_id)
        self.assertEqual(
            tuple(sample.sample_id for sample in workspace.acceptance_samples),
            (
                "autodiff_experiment_boundary_confirmation",
                "autodiff_data_ingress_sample_loading",
                "autodiff_teaching_sample",
                "computation_graph_execution_graph_reproduction",
            ),
        )
        self.assertEqual(
            tuple(entry.entry_id for entry in workspace.integration_entries),
            (
                _autodiff_module.HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID,
                "hala.ml.autodiff.scheduler_trace_entry",
                "hala.ml.autodiff.project_gradient_entry",
            ),
        )
        self.assertNotEqual(workspace.entry_id, workspace.integration_entries[0].entry_id)
        self.assertEqual(workspace.asset_path, HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET)
        self.assertEqual(workspace.acceptance_evaluation.evaluated_sample_count, 4)
        self.assertEqual(
            workspace.acceptance_evaluation,
            hala_ml_autodiff_acceptance_evaluation(workspace.acceptance_samples),
        )
        assert workspace_asset_json is not None
        self.assertIn('"selected_case_id": null', workspace_asset_json)

    def test_workspace_routes_bind_integration_targets_to_formal_objects(self) -> None:
        workspace = hala_ml_autodiff_workspace_entry(frozen=True)
        routes = hala_ml_autodiff_workspace_routes(frozen=True)
        foundation_doc_json = hala_ml_autodiff_asset_json(
            HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET
        )
        scheduler_route = hala_ml_autodiff_workspace_route_find(
            "task_scheduler",
            frozen=True,
        )
        desktop_route = hala_ml_autodiff_workspace_route_find(
            _autodiff_module.HALA_ML_AUTODIFF_DESKTOP_WORKSPACE_ENTRY_ID,
            frozen=True,
        )
        surface_contract = _autodiff_module._autodiff_surface_view_contract()
        runtime_surface = _autodiff_module.hala_ml_autodiff_surface_packet(frozen=False)
        frozen_surface = _autodiff_module.hala_ml_autodiff_surface_packet(frozen=True)

        self.assertTrue(all(isinstance(route, AutodiffWorkspaceRoute) for route in routes))
        self.assertEqual(
            tuple(route.target_system for route in routes),
            _autodiff_module.hala_ml_autodiff_integration_targets(),
        )
        self.assertEqual(
            tuple(route.entry_id for route in routes),
            tuple(entry.entry_id for entry in workspace.integration_entries),
        )
        self.assertIsNotNone(desktop_route)
        assert desktop_route is not None
        self.assertEqual(desktop_route.primary_object_id, "computation_graph_snapshot")
        self.assertEqual(
            desktop_route.required_workflows,
            hala_ml_autodiff_formal_object_find(
                "computation_graph_snapshot"
            ).required_by_workflows,
        )
        self.assertEqual(
            desktop_route.selected_sample_ids,
            tuple(sample.sample_id for sample in workspace.acceptance_samples),
        )
        self.assertEqual(desktop_route.documentation_assets, workspace.documentation_assets)
        self.assertEqual(
            desktop_route.acceptance_gate_ids,
            tuple(gate.gate_id for gate in hala_ml_autodiff_acceptance_gates()),
        )
        self.assertIsNotNone(scheduler_route)
        assert scheduler_route is not None
        self.assertEqual(scheduler_route.primary_object_id, "backpropagation_trace")
        self.assertIsNone(hala_ml_autodiff_workspace_route_find("missing_route", frozen=True))
        assert foundation_doc_json is not None
        self.assertIn('"workspace_routes": [', foundation_doc_json)
        self.assertIn('"required_workflows": [', foundation_doc_json)
        self.assertIn('"target_system": "task_scheduler"', foundation_doc_json)
        self.assertIn(
            "hala_ml_autodiff_workspace_routes(frozen=False)",
            surface_contract["runtime_detected_view"]["entry_points"],
        )
        self.assertIn(
            "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=False)",
            surface_contract["runtime_detected_view"]["entry_points"],
        )
        self.assertIn(
            "hala_ml_autodiff_workspace_routes(frozen=True)",
            surface_contract["foundation_frozen_view"]["entry_points"],
        )
        self.assertIn(
            "hala_ml_autodiff_workspace_route_find('<entry_or_target>', frozen=True)",
            surface_contract["foundation_frozen_view"]["entry_points"],
        )
        self.assertIn("workspace_route", runtime_surface.operations)
        self.assertIn("workspace_routes", runtime_surface.operations)
        self.assertIn("workspace_route", frozen_surface.operations)
        self.assertIn("workspace_routes", frozen_surface.operations)
        self.assertIn("AutodiffWorkspaceRoute", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_workspace_routes", _autodiff_module.__all__)
        self.assertIn("hala_ml_autodiff_workspace_route_find", _autodiff_module.__all__)

    def test_workspace_entry_case_id_selects_requested_sample_and_syncs_evaluation(
        self,
    ) -> None:
        workspace = hala_ml_autodiff_workspace_entry(
            case_id="computation_graph_execution_graph_reproduction",
            frozen=True,
        )

        self.assertEqual(
            workspace.selected_case_id,
            "computation_graph_execution_graph_reproduction",
        )
        self.assertEqual(
            tuple(sample.sample_id for sample in workspace.acceptance_samples),
            ("computation_graph_execution_graph_reproduction",),
        )
        self.assertEqual(workspace.acceptance_evaluation.evaluated_sample_count, 1)
        self.assertEqual(
            workspace.acceptance_evaluation,
            hala_ml_autodiff_acceptance_evaluation(workspace.acceptance_samples),
        )
        self.assertEqual(
            workspace.acceptance_evaluation.metrics["max_relative_error"],
            workspace.acceptance_samples[0].derivative_consistency_report.max_rel_error,
        )
        route = hala_ml_autodiff_workspace_route_find(
            "project_space",
            case_id="computation_graph_execution_graph_reproduction",
            frozen=True,
        )

        self.assertIsNotNone(route)
        assert route is not None
        self.assertEqual(
            route.selected_sample_ids,
            ("computation_graph_execution_graph_reproduction",),
        )
        self.assertEqual(
            route.selected_workflow_ids,
            ("model_selection_and_training_configuration",),
        )

    def test_workspace_entry_workflow_id_filters_training_public_samples_and_routes(
        self,
    ) -> None:
        workflow_id = "model_selection_and_training_configuration"
        expected_sample_ids = tuple(
            sample.sample_id
            for sample in hala_ml_autodiff_acceptance_sample_packets()
            if sample.public and sample.workflow_id == workflow_id
        )

        workspace = hala_ml_autodiff_workspace_entry(
            workflow_id=workflow_id,
            frozen=True,
        )
        route = hala_ml_autodiff_workspace_route_find(
            "project_space",
            workflow_id=workflow_id,
            frozen=True,
        )

        self.assertEqual(len(expected_sample_ids), 2)
        self.assertIsNone(workspace.selected_case_id)
        self.assertEqual(
            tuple(sample.sample_id for sample in workspace.acceptance_samples),
            expected_sample_ids,
        )
        self.assertEqual(
            {sample.workflow_id for sample in workspace.acceptance_samples},
            {workflow_id},
        )
        self.assertEqual(
            workspace.acceptance_evaluation.evaluated_sample_count,
            len(expected_sample_ids),
        )
        self.assertIsNotNone(route)
        assert route is not None
        self.assertEqual(route.selected_sample_ids, expected_sample_ids)
        self.assertEqual(route.selected_workflow_ids, (workflow_id,))

    def test_workspace_entry_rejects_unknown_case_id(self) -> None:
        with self.assertRaisesRegex(ValueError, "unknown autodiff workspace entry case_id"):
            hala_ml_autodiff_workspace_entry(case_id="missing_case")

    def test_workspace_entry_rejects_combining_workflow_id_with_case_id(self) -> None:
        with self.assertRaisesRegex(
            ValueError,
            "cannot combine autodiff workspace entry case_id with workflow_id",
        ):
            hala_ml_autodiff_workspace_entry(
                case_id="autodiff_teaching_sample",
                workflow_id="model_selection_and_training_configuration",
                frozen=True,
            )

    def test_training_sample_packet_promotes_fit_result_into_formal_sample(self) -> None:
        X, y, config = self._linear_fit_fixture()

        result = hala_ml_autodiff_linear_reg_fit(X, y, config=config, backend="python")
        sample = hala_ml_autodiff_training_sample_packet(
            result,
            sample_id="linear_regression_training_sample",
            scenario="Linear regression training sample",
        )

        self.assertEqual(sample.sample_id, "linear_regression_training_sample")
        self.assertEqual(sample.scenario, "Linear regression training sample")
        self.assertEqual(sample.workflow_id, "model_selection_and_training_configuration")
        self.assertEqual(sample.reference_profile, "jax_result_explanation_threshold")
        self.assertFalse(sample.public)
        self.assertEqual(
            sample.asset_path,
            "packages/model_training_result_object_pack/linear_regression_training_sample.json",
        )
        self.assertEqual(sample.documentation_asset, sample.asset_path)
        self.assertEqual(sample.gradient_object, result.report.final_gradient_object)
        self.assertEqual(
            sample.backpropagation_trace,
            result.report.final_backpropagation_trace,
        )
        self.assertEqual(
            sample.derivative_consistency_report,
            result.report.final_derivative_consistency_report,
        )
        self.assertEqual(
            sample.computation_graph_snapshot,
            result.report.final_computation_graph_snapshot,
        )
        self.assertEqual(sample.diagnostics[0].code, "HALA_ML_AUTODIFF_TRAINING_SAMPLE")
        self.assertEqual(sample.diagnostics[0].context["backend"], "python")

    def test_workspace_entry_accepts_explicit_training_samples(self) -> None:
        X, y, config = self._linear_fit_fixture()
        result = hala_ml_autodiff_linear_reg_fit(X, y, config=config, backend="python")
        sample = hala_ml_autodiff_training_sample_packet(
            result,
            sample_id="linear_regression_training_sample",
            scenario="Linear regression training sample",
        )

        workspace = hala_ml_autodiff_workspace_entry(samples=(sample,), frozen=True)

        self.assertEqual(workspace.selected_case_id, sample.sample_id)
        self.assertEqual(workspace.acceptance_samples, (sample,))
        self.assertEqual(workspace.acceptance_evaluation.evaluated_sample_count, 1)
        self.assertIn(sample.documentation_asset, workspace.documentation_assets)
        self.assertEqual(
            workspace.acceptance_evaluation,
            hala_ml_autodiff_acceptance_evaluation((sample,)),
        )
        self.assertTrue(workspace.acceptance_evaluation.passed)

    def test_workspace_entry_rejects_case_id_when_explicit_samples_are_provided(
        self,
    ) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packets()[0]

        with self.assertRaisesRegex(
            ValueError,
            "cannot combine autodiff workspace entry case_id with explicit samples",
        ):
            hala_ml_autodiff_workspace_entry(
                case_id="autodiff_teaching_sample",
                samples=(sample,),
                frozen=True,
            )

    def test_workspace_entry_rejects_workflow_id_when_explicit_samples_are_provided(
        self,
    ) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packets()[0]

        with self.assertRaisesRegex(
            ValueError,
            "cannot combine autodiff workspace entry workflow_id with explicit samples",
        ):
            hala_ml_autodiff_workspace_entry(
                workflow_id=sample.workflow_id,
                samples=(sample,),
                frozen=True,
            )

    def test_refresh_assets_writes_explicit_training_sample_bundle(self) -> None:
        X, y, config = self._linear_fit_fixture()
        result = hala_ml_autodiff_linear_reg_fit(X, y, config=config, backend="python")
        sample = hala_ml_autodiff_training_sample_packet(
            result,
            sample_id="linear_regression_training_sample",
            scenario="Linear regression training sample",
            documentation_asset=(
                "packages/model_training_result_object_pack/"
                "linear_regression_training_sample_documentation.json"
            ),
        )

        with TemporaryDirectory(prefix="hala-autodiff-training-sample-") as asset_root:
            written = hala_ml_autodiff_refresh_assets(
                asset_root,
                frozen=True,
                samples=(sample,),
            )
            sample_asset_json = hala_ml_autodiff_asset_json(
                sample.asset_path,
                frozen=True,
                samples=(sample,),
            )
            documentation_asset_json = hala_ml_autodiff_asset_json(
                sample.documentation_asset,
                frozen=True,
                samples=(sample,),
            )
            workspace_asset_json = hala_ml_autodiff_asset_json(
                HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
                frozen=True,
                samples=(sample,),
            )
            gradient_asset_json = hala_ml_autodiff_asset_json(
                HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
                frozen=True,
                samples=(sample,),
            )

        self.assertIn(sample.asset_path, written)
        self.assertIn(sample.documentation_asset, written)
        assert sample_asset_json is not None
        assert documentation_asset_json is not None
        assert workspace_asset_json is not None
        assert gradient_asset_json is not None
        self.assertIn('"sample_id": "linear_regression_training_sample"', sample_asset_json)
        self.assertIn('"sample_id": "linear_regression_training_sample"', documentation_asset_json)
        self.assertIn('"selected_case_id": "linear_regression_training_sample"', workspace_asset_json)
        self.assertIn(sample.documentation_asset, workspace_asset_json)
        self.assertIn('"sample_id": "linear_regression_training_sample"', gradient_asset_json)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_sample_packet_lookup_native_bridge_matches_python_contract(self) -> None:
        native_sample = hala_ml_autodiff_acceptance_sample_packet(
            "computation_graph_execution_graph_reproduction"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_sample = hala_ml_autodiff_acceptance_sample_packet(
                "computation_graph_execution_graph_reproduction"
            )

        self.assertEqual(native_sample, python_sample)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_sample_packet_collection_native_bridge_matches_python_contract(
        self,
    ) -> None:
        native_samples = hala_ml_autodiff_acceptance_sample_packets()
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_samples = hala_ml_autodiff_acceptance_sample_packets()

        self.assertEqual(native_samples, python_samples)

    def test_acceptance_evaluation_explicit_samples_match_frozen_contract(self) -> None:
        evaluation = hala_ml_autodiff_acceptance_evaluation(
            hala_ml_autodiff_acceptance_sample_packets()
        )
        asset_json = hala_ml_autodiff_asset_json(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET)

        self.assertEqual(evaluation.schema_version, HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION)
        self.assertEqual(evaluation.version_tag, HALA_ML_AUTODIFF_OBJECT_VERSION_TAG)
        self.assertEqual(evaluation.asset_path, HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET)
        self.assertEqual(evaluation.evaluated_sample_count, 4)
        self.assertEqual(evaluation.failing_gate_count, 0)
        self.assertEqual(evaluation.diagnostic_count, len(evaluation.diagnostics))
        self.assertTrue(evaluation.functional_completeness_passed)
        self.assertTrue(evaluation.numerical_stability_passed)
        self.assertTrue(evaluation.performance_ceiling_passed)
        self.assertTrue(evaluation.passed)
        self.assertEqual(evaluation.failing_gate_ids, ())
        assert asset_json is not None
        self.assertIn('"schema_version": 1', asset_json)
        self.assertIn('"version_tag": "hala.ml.autodiff.foundation.v1"', asset_json)
        self.assertIn(
            '"asset_path": "regression_reports/acceptance_evaluation.json"',
            asset_json,
        )
        self.assertIn('"diagnostic_count": 10', asset_json)
        self.assertIn('"evaluated_sample_count": 4', asset_json)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_evaluation_native_bridge_matches_python_contract(self) -> None:
        native_evaluation = hala_ml_autodiff_acceptance_evaluation()
        python_evaluation = hala_ml_autodiff_acceptance_evaluation(
            hala_ml_autodiff_acceptance_sample_packets()
        )

        self.assertEqual(native_evaluation, python_evaluation)
        self.assertEqual(
            hala_ml_autodiff_hardware_promotion_evaluation().acceptance_evaluation,
            native_evaluation,
        )
        self.assertEqual(
            hala_ml_autodiff_workspace_entry().acceptance_evaluation,
            native_evaluation,
        )

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_workspace_entry_native_bridge_matches_python_contract(self) -> None:
        native_entry = hala_ml_autodiff_workspace_entry(
            case_id="computation_graph_execution_graph_reproduction"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_entry = hala_ml_autodiff_workspace_entry(
                case_id="computation_graph_execution_graph_reproduction"
            )

        self.assertEqual(
            tuple(sample.sample_id for sample in native_entry.acceptance_samples),
            ("computation_graph_execution_graph_reproduction",),
        )
        self.assertEqual(native_entry.acceptance_evaluation.evaluated_sample_count, 1)
        normalized_native_entry = replace(
            native_entry,
            foundation_packet=replace(
                native_entry.foundation_packet,
                surface_packet=python_entry.foundation_packet.surface_packet,
            ),
        )
        self.assertEqual(normalized_native_entry, python_entry)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_workspace_entry_workflow_native_bridge_matches_python_contract(self) -> None:
        native_entry = hala_ml_autodiff_workspace_entry(
            workflow_id="model_selection_and_training_configuration"
        )
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_entry = hala_ml_autodiff_workspace_entry(
                workflow_id="model_selection_and_training_configuration"
            )

        self.assertIsNone(native_entry.selected_case_id)
        self.assertEqual(
            tuple(sample.sample_id for sample in native_entry.acceptance_samples),
            tuple(sample.sample_id for sample in python_entry.acceptance_samples),
        )
        self.assertEqual(
            {sample.workflow_id for sample in native_entry.acceptance_samples},
            {"model_selection_and_training_configuration"},
        )
        self.assertEqual(
            native_entry.acceptance_evaluation.evaluated_sample_count,
            len(native_entry.acceptance_samples),
        )
        normalized_native_entry = replace(
            native_entry,
            foundation_packet=replace(
                native_entry.foundation_packet,
                surface_packet=python_entry.foundation_packet.surface_packet,
            ),
        )
        self.assertEqual(normalized_native_entry, python_entry)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_evaluation_native_bridge_supports_explicit_frozen_sample_subsets(self) -> None:
        frozen_samples = hala_ml_autodiff_acceptance_sample_packets()
        selected_samples = (frozen_samples[3], frozen_samples[1], frozen_samples[0])

        native_evaluation = hala_ml_autodiff_acceptance_evaluation(selected_samples)
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_evaluation = hala_ml_autodiff_acceptance_evaluation(selected_samples)

        self.assertEqual(native_evaluation, python_evaluation)
        self.assertEqual(native_evaluation.evaluated_sample_count, len(selected_samples))
        self.assertEqual(native_evaluation.failing_gate_count, 0)
        self.assertTrue(native_evaluation.passed)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_acceptance_evaluation_custom_samples_fall_back_to_python_contract(self) -> None:
        frozen_sample = hala_ml_autodiff_acceptance_sample_packets()[0]
        custom_sample = replace(
            frozen_sample,
            derivative_consistency_report=replace(
                frozen_sample.derivative_consistency_report,
                max_rel_error=1.5e-6,
            ),
        )

        evaluation = hala_ml_autodiff_acceptance_evaluation((custom_sample,))
        with mock.patch.object(_autodiff_module, "_autodiff_native_library", return_value=None):
            python_evaluation = hala_ml_autodiff_acceptance_evaluation((custom_sample,))

        self.assertEqual(evaluation, python_evaluation)
        self.assertEqual(evaluation.evaluated_sample_count, 1)
        self.assertEqual(evaluation.failing_gate_ids, ("derivative_consistency_relative_error",))
        gate = hala_ml_autodiff_acceptance_gate_find(evaluation.failing_gate_ids[0])
        assert gate is not None
        self.assertEqual(gate.metric_id, "max_relative_error")
        self.assertEqual(gate.comparator, "<=")
        self.assertFalse(evaluation.numerical_stability_passed)
        self.assertFalse(evaluation.passed)

    def test_acceptance_evaluation_rejects_empty_explicit_samples(self) -> None:
        with self.assertRaisesRegex(
            ValueError,
            "explicit autodiff acceptance samples must not be empty",
        ):
            hala_ml_autodiff_acceptance_evaluation(())

    def test_acceptance_evaluation_rejects_duplicate_explicit_samples(self) -> None:
        frozen_sample = hala_ml_autodiff_acceptance_sample_packets()[0]

        with self.assertRaisesRegex(
            ValueError,
            "duplicate autodiff acceptance sample_id",
        ):
            hala_ml_autodiff_acceptance_evaluation((frozen_sample, frozen_sample))

    def test_linear_regression_fit_report_freezes_formal_object_contracts(self) -> None:
        X, y, config = self._linear_fit_fixture()

        result = hala_ml_autodiff_linear_reg_fit(X, y, config=config, backend="python")

        self._assert_fit_report_formal_contract(
            result.report,
            parameter_name="linear_regression_weight",
            graph_id="autodiff_linear_regression_training",
            tensor_shape=(1, 1),
            backend="python",
        )
        np.testing.assert_allclose(result.predict(X), y, atol=1.0e-2)
        np.testing.assert_allclose(result.coef_, np.asarray([2.0]), atol=1.0e-2)
        self.assertAlmostEqual(result.intercept_, 1.0, delta=1.0e-2)
        self.assertGreaterEqual(result.score(X, y), 0.999999)
        self.assertLessEqual(result.report.final_loss, 1.0e-4)

    def test_binary_logistic_fit_report_freezes_formal_object_contracts(self) -> None:
        X, y, config = self._binary_logistic_fit_fixture()

        result = hala_ml_autodiff_binary_logistic_reg_fit(X, y, config=config, backend="python")

        self._assert_fit_report_formal_contract(
            result.report,
            parameter_name="binary_logistic_weight",
            graph_id="autodiff_binary_logistic_training",
            tensor_shape=(1, 1),
            backend="python",
        )
        np.testing.assert_array_equal(result.predict(X), y.astype(np.int64))
        self.assertGreaterEqual(result.score(X, y), 0.999999)
        self.assertGreaterEqual(result.report.final_accuracy, 0.999)
        self.assertLessEqual(result.report.final_loss, 2.0e-1)

    def test_multiclass_logistic_fit_report_freezes_formal_object_contracts(self) -> None:
        X, y, config = self._multiclass_logistic_fit_fixture()

        result = hala_ml_autodiff_multiclass_logistic_reg_fit(
            X,
            y,
            3,
            config=config,
            backend="python",
        )

        self._assert_fit_report_formal_contract(
            result.report,
            parameter_name="multiclass_logistic_weight",
            graph_id="autodiff_multiclass_logistic_training",
            tensor_shape=(1, 3),
            backend="python",
        )
        np.testing.assert_array_equal(result.predict(X), y)
        self.assertEqual(result.model.n_classes, 3)
        self.assertGreaterEqual(result.score(X, y), 0.999999)
        self.assertGreaterEqual(result.report.final_accuracy, 0.999)
        self.assertLessEqual(result.report.final_loss, 2.5e-1)

    @unittest.skipUnless(
        _autodiff_module._autodiff_native_library() is not None,
        "ctypes autodiff backend is not available in this workspace",
    )
    def test_native_fit_reports_match_python_training_contracts(self) -> None:
        linear_X, linear_y, linear_config = self._linear_fit_fixture()
        native_linear = hala_ml_autodiff_linear_reg_fit(
            linear_X,
            linear_y,
            config=linear_config,
            backend="c_ctypes",
        )
        python_linear = hala_ml_autodiff_linear_reg_fit(
            linear_X,
            linear_y,
            config=linear_config,
            backend="python",
        )
        self._assert_fit_report_formal_contract(
            native_linear.report,
            parameter_name="linear_regression_weight",
            graph_id="autodiff_linear_regression_training",
            tensor_shape=(1, 1),
            backend="c_ctypes",
        )
        self.assertEqual(native_linear.report.status_name, python_linear.report.status_name)
        self.assertEqual(
            native_linear.report.final_gradient_object.parameter_name,
            python_linear.report.final_gradient_object.parameter_name,
        )
        self.assertEqual(
            native_linear.report.final_backpropagation_trace.graph_id,
            python_linear.report.final_backpropagation_trace.graph_id,
        )
        self.assertEqual(
            native_linear.report.final_computation_graph_snapshot.graph_id,
            python_linear.report.final_computation_graph_snapshot.graph_id,
        )
        self.assertAlmostEqual(
            native_linear.report.final_loss,
            python_linear.report.final_loss,
            delta=1.0e-4,
        )
        np.testing.assert_allclose(
            native_linear.predict(linear_X),
            python_linear.predict(linear_X),
            atol=1.0e-2,
        )

        binary_X, binary_y, binary_config = self._binary_logistic_fit_fixture()
        native_binary = hala_ml_autodiff_binary_logistic_reg_fit(
            binary_X,
            binary_y,
            config=binary_config,
            backend="c_ctypes",
        )
        python_binary = hala_ml_autodiff_binary_logistic_reg_fit(
            binary_X,
            binary_y,
            config=binary_config,
            backend="python",
        )
        self._assert_fit_report_formal_contract(
            native_binary.report,
            parameter_name="binary_logistic_weight",
            graph_id="autodiff_binary_logistic_training",
            tensor_shape=(1, 1),
            backend="c_ctypes",
        )
        self.assertEqual(native_binary.report.status_name, python_binary.report.status_name)
        self.assertEqual(
            native_binary.report.final_gradient_object.parameter_name,
            python_binary.report.final_gradient_object.parameter_name,
        )
        self.assertEqual(
            native_binary.report.final_backpropagation_trace.graph_id,
            python_binary.report.final_backpropagation_trace.graph_id,
        )
        self.assertEqual(
            native_binary.report.final_computation_graph_snapshot.graph_id,
            python_binary.report.final_computation_graph_snapshot.graph_id,
        )
        self.assertAlmostEqual(
            native_binary.report.final_loss,
            python_binary.report.final_loss,
            delta=5.0e-2,
        )
        self.assertAlmostEqual(
            native_binary.report.final_accuracy,
            python_binary.report.final_accuracy,
            delta=1.0e-12,
        )
        np.testing.assert_array_equal(
            native_binary.predict(binary_X),
            python_binary.predict(binary_X),
        )

        multi_X, multi_y, multi_config = self._multiclass_logistic_fit_fixture()
        native_multi = hala_ml_autodiff_multiclass_logistic_reg_fit(
            multi_X,
            multi_y,
            3,
            config=multi_config,
            backend="c_ctypes",
        )
        python_multi = hala_ml_autodiff_multiclass_logistic_reg_fit(
            multi_X,
            multi_y,
            3,
            config=multi_config,
            backend="python",
        )
        self._assert_fit_report_formal_contract(
            native_multi.report,
            parameter_name="multiclass_logistic_weight",
            graph_id="autodiff_multiclass_logistic_training",
            tensor_shape=(1, 3),
            backend="c_ctypes",
        )
        self.assertEqual(native_multi.report.status_name, python_multi.report.status_name)
        self.assertEqual(
            native_multi.report.final_gradient_object.parameter_name,
            python_multi.report.final_gradient_object.parameter_name,
        )
        self.assertEqual(
            native_multi.report.final_backpropagation_trace.graph_id,
            python_multi.report.final_backpropagation_trace.graph_id,
        )
        self.assertEqual(
            native_multi.report.final_computation_graph_snapshot.graph_id,
            python_multi.report.final_computation_graph_snapshot.graph_id,
        )
        self.assertAlmostEqual(
            native_multi.report.final_loss,
            python_multi.report.final_loss,
            delta=8.0e-2,
        )
        self.assertAlmostEqual(
            native_multi.report.final_accuracy,
            python_multi.report.final_accuracy,
            delta=1.0e-12,
        )
        np.testing.assert_array_equal(
            native_multi.predict(multi_X),
            python_multi.predict(multi_X),
        )

    def test_refresh_assets_round_trip_preserves_frozen_bundle(self) -> None:
        with TemporaryDirectory(prefix="hala-autodiff-foundation-") as asset_root:
            written = hala_ml_autodiff_refresh_assets(asset_root)
            report = hala_ml_autodiff_asset_consistency_report(asset_root)

        self.assertTrue(report.passed)
        self.assertEqual(set(written), set(report.checked_assets))
        self.assertEqual(report.missing_assets, ())
        self.assertEqual(report.invalid_assets, ())
        self.assertEqual(report.drifted_assets, ())
        self.assertIn(HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET, written)
        self.assertIn(HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET, written)
        self.assertIn(HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET, written)
        self.assertEqual(report.diagnostics[-1].code, "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED")

    def test_asset_consistency_report_passes_for_explicit_training_sample_bundle(
        self,
    ) -> None:
        X, y, config = self._linear_fit_fixture()
        result = hala_ml_autodiff_linear_reg_fit(X, y, config=config, backend="python")
        sample = hala_ml_autodiff_training_sample_packet(
            result,
            sample_id="linear_regression_training_sample",
            scenario="Linear regression training sample",
            documentation_asset=(
                "packages/model_training_result_object_pack/"
                "linear_regression_training_sample_documentation.json"
            ),
        )

        with TemporaryDirectory(prefix="hala-autodiff-training-sample-") as asset_root:
            written = hala_ml_autodiff_refresh_assets(
                asset_root,
                frozen=True,
                samples=(sample,),
            )
            report = hala_ml_autodiff_asset_consistency_report(
                asset_root,
                frozen=True,
                samples=(sample,),
            )

        self.assertTrue(report.passed)
        self.assertEqual(set(written), set(report.checked_assets))
        self.assertEqual(report.missing_assets, ())
        self.assertEqual(report.invalid_assets, ())
        self.assertEqual(report.drifted_assets, ())
        self.assertIn(sample.asset_path, report.checked_assets)
        self.assertIn(sample.documentation_asset, report.checked_assets)
        self.assertEqual(report.diagnostics[-1].code, "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_PASSED")

    def test_asset_consistency_report_for_workflow_filters_to_selected_public_samples(
        self,
    ) -> None:
        workflow_id = "model_selection_and_training_configuration"

        with TemporaryDirectory(prefix="hala-autodiff-workflow-assets-") as asset_root:
            written = hala_ml_autodiff_refresh_assets(
                asset_root,
                frozen=True,
                workflow_id=workflow_id,
            )
            report = hala_ml_autodiff_asset_consistency_report(
                asset_root,
                frozen=True,
                workflow_id=workflow_id,
            )
            selected_sample_json = hala_ml_autodiff_asset_json(
                _autodiff_module.HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
                frozen=True,
                workflow_id=workflow_id,
            )
            excluded_sample_json = hala_ml_autodiff_asset_json(
                _autodiff_module.HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
                frozen=True,
                workflow_id=workflow_id,
            )

        self.assertTrue(report.passed)
        self.assertEqual(set(written), set(report.checked_assets))
        self.assertIn(_autodiff_module.HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET, written)
        self.assertIn(_autodiff_module.HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET, written)
        self.assertNotIn(
            _autodiff_module.HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
            written,
        )
        self.assertNotIn(
            _autodiff_module.HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
            written,
        )
        self.assertIsNotNone(selected_sample_json)
        self.assertIsNone(excluded_sample_json)

    def test_asset_bundle_rejects_combining_workflow_filter_with_explicit_samples(
        self,
    ) -> None:
        sample = hala_ml_autodiff_acceptance_sample_packets()[0]

        with self.assertRaisesRegex(
            ValueError,
            "cannot combine autodiff asset workflow_id with explicit samples",
        ):
            _autodiff_module.hala_ml_autodiff_asset_bundle(
                frozen=True,
                samples=(sample,),
                workflow_id=sample.workflow_id,
            )

    def test_asset_consistency_report_flags_missing_and_drifted_assets(self) -> None:
        with TemporaryDirectory(prefix="hala-autodiff-foundation-") as asset_root:
            asset_root_path = Path(asset_root)
            hala_ml_autodiff_refresh_assets(asset_root_path)
            (asset_root_path / HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET).unlink()
            (
                asset_root_path / HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET
            ).write_text(
                '{"asset_path":"regression_reports/acceptance_evaluation.json","passed":false}',
                encoding="utf-8",
            )
            report = hala_ml_autodiff_asset_consistency_report(asset_root_path)

        self.assertFalse(report.passed)
        self.assertEqual(report.missing_assets, (HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,))
        self.assertEqual(report.invalid_assets, ())
        self.assertEqual(
            report.drifted_assets,
            (HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,),
        )
        self.assertEqual(
            [diagnostic.code for diagnostic in report.diagnostics],
            [
                "HALA_ML_AUTODIFF_ASSET_MISSING",
                "HALA_ML_AUTODIFF_ASSET_DRIFT",
                "HALA_ML_AUTODIFF_ASSET_CONSISTENCY_FAILED",
            ],
        )

    def test_checked_in_frozen_assets_match_generated_bundle(self) -> None:
        report = hala_ml_autodiff_asset_consistency_report(
            _autodiff_module._autodiff_asset_root()
        )

        self.assertTrue(
            report.passed,
            "checked-in autodiff foundation assets drifted from the generated bundle: "
            f"missing={report.missing_assets}, invalid={report.invalid_assets}, "
            f"drifted={report.drifted_assets}",
        )
        self.assertEqual(report.missing_assets, ())
        self.assertEqual(report.invalid_assets, ())
        self.assertEqual(report.drifted_assets, ())


if __name__ == "__main__":
    unittest.main()
