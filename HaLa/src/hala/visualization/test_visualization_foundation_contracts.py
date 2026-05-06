import json
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path

import hala.visualization as visualization_module

from hala.visualization import (
    HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
    Visualization2DBackflowContract,
    Visualization2DBackflowReusePoint,
    Visualization2DBackflowWorkflowRelationship,
    Visualization2DCommitmentLevel,
    Visualization2DDiagnosticCode,
    Visualization2DDiagnosticContracts,
    Visualization2DDiagnosticTagRequirement,
    Visualization2DExternalBridgePolicy,
    Visualization2DExternalBridgePlan,
    Visualization2DFoundationAssetValidationChecks,
    Visualization2DFoundationAssetValidationMissingAssets,
    Visualization2DFoundationAssetValidationSummary,
    Visualization2DHardwareEvaluationLane,
    Visualization2DPreviewSurfaceContract,
    Visualization2DReferenceRelationshipContract,
    Visualization2DRelationshipContracts,
    Visualization2DAcceptanceSample,
    Visualization2DFrozenAssetAlignmentReport,
    Visualization2DFrozenAssetDriftEntry,
    Visualization2DFoundationFreezeManifest,
    Visualization2DPerformanceBaseline,
    Visualization2DPerformanceBaselineProfile,
    Visualization2DSharedFoundationRelationshipContract,
    Visualization2DStage,
    Visualization2DViewAssetLoadPlan,
    Visualization2DWholeMachineCommitment,
    Visualization2DWholeMachineRoute,
    Visualization2DWorkspaceArchiveManifest,
    Visualization2DWorkspaceSurfaceRecord,
    Visualization2DWorkspaceTemplates,
    Visualization2DWorkflowRelationshipContract,
    foundation_asset_validation_summary as foundation_asset_validation_summary_alias,
    frozen_asset_alignment_report as frozen_asset_alignment_report_alias,
    hala_visualization_2d_acceptance_sample,
    hala_visualization_2d_acceptance_report,
    hala_visualization_2d_acceptance_sample_package,
    hala_visualization_2d_acceptance_sample_report,
    hala_visualization_2d_archive_foundation,
    hala_visualization_2d_archive_result_object_package,
    hala_visualization_2d_archive_workspace,
    hala_visualization_2d_backflow_contract,
    hala_visualization_2d_diagnostic_contracts,
    hala_visualization_2d_external_bridge_plan,
    hala_visualization_2d_foundation_asset_validation_summary,
    hala_visualization_2d_foundation_asset_validation_summary_contract,
    hala_visualization_2d_frozen_asset_alignment_report,
    hala_visualization_2d_frozen_asset_alignment_report_contract,
    hala_visualization_2d_foundation_backflow_targets,
    hala_visualization_2d_foundation_readiness,
    hala_visualization_2d_performance_baseline,
    hala_visualization_2d_preview_surface_contract,
    hala_visualization_2d_relationship_contracts,
    hala_visualization_2d_scene_cache_package,
    hala_visualization_2d_teaching_sample_package,
    hala_visualization_2d_foundation_freeze_manifest,
    hala_visualization_2d_template_validation_report,
    hala_visualization_2d_whole_machine_route,
    hala_visualization_2d_workspace_archive_asset,
    hala_visualization_2d_workspace_archive_assets,
    hala_visualization_2d_workspace_archive_manifest,
    hala_visualization_2d_view_asset_load_plan,
    hala_visualization_2d_workspace_formal_object_template,
    hala_visualization_2d_workspace_package_template,
    hala_visualization_2d_workspace_surface_record,
    hala_visualization_2d_workspace_surface_records,
    hala_visualization_2d_workspace_entry,
    hala_visualization_2d_workspace_templates,
    hala_visualization_2d_whole_machine_commitment,
    hala_visualization_2d_whole_machine_routes,
    hala_visualization_2d_workflow_bundle,
    hala_visualization_2d_regression_sample_pack,
)
from hala.visualization.export import (
    archive_visualization_foundation,
    archive_visualization_package,
    archive_visualization_workspace,
    foundation_asset_validation_summary as export_foundation_asset_validation_summary,
    frozen_asset_alignment_report as export_frozen_asset_alignment_report,
    workspace_archive_asset,
    workspace_archive_assets,
    workspace_archive_manifest,
    workspace_surface_record,
    workspace_surface_records,
    view_asset_load_plan as export_view_asset_load_plan,
)


class VisualizationFoundationContractTests(unittest.TestCase):
    def test_backflow_contract_is_promoted_to_typed_writeback_governance_surface(self) -> None:
        backflow = hala_visualization_2d_backflow_contract()
        reuse_points = {
            item.reuse_id: item
            for item in backflow.shared_foundation_reuse_points
        }
        workflow_relationships = {
            item.workflow_id: item.outputs
            for item in backflow.workflow_relationships
        }

        self.assertIsInstance(backflow, Visualization2DBackflowContract)
        self.assertEqual(backflow.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertIs(backflow.workflow_stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertTrue(backflow.foundation_freeze_ready)
        self.assertIs(backflow, hala_visualization_2d_backflow_contract())
        self.assertEqual(
            backflow.foundation_backflow_targets,
            hala_visualization_2d_foundation_backflow_targets(),
        )
        self.assertTrue(
            all(
                isinstance(item, Visualization2DBackflowReusePoint)
                for item in backflow.shared_foundation_reuse_points
            )
        )
        self.assertTrue(
            all(
                isinstance(item, Visualization2DBackflowWorkflowRelationship)
                for item in backflow.workflow_relationships
            )
        )
        self.assertIsInstance(
            backflow.external_bridge_policy,
            Visualization2DExternalBridgePolicy,
        )
        self.assertEqual(
            reuse_points["shared_visualization_diagnostic_contract"].diagnostic_tags,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
        )
        self.assertIs(
            reuse_points["shared_visualization_render_regression_baseline"].commitment,
            Visualization2DCommitmentLevel.PUBLIC_MAINLINE,
        )
        self.assertEqual(
            workflow_relationships["render_strategy_and_graphic_configuration"],
            (
                "visualization_result_object_pack/plot_result_package",
                "render_scene_cache_pack/plot_scene_cache",
                "visual_regression_gallery",
            ),
        )
        self.assertIn("benchmark_profile", backflow.required_reuse_kinds)
        self.assertEqual(backflow.shared_foundation_alignment["numeric_core"], "numeric.special_function_core")
        self.assertIn("native preview outputs", backflow.external_bridge_policy.exit_condition)
        self.assertIn("visualization_2d_workspace_templates", backflow.supporting_assets)

    def test_relationship_contracts_preserve_stage_and_version(self) -> None:
        contracts = hala_visualization_2d_relationship_contracts()

        self.assertIsInstance(contracts, Visualization2DRelationshipContracts)
        self.assertEqual(contracts.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertEqual(contracts.stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertIs(contracts, hala_visualization_2d_relationship_contracts())

    def test_relationship_contracts_freeze_the_three_direct_workflow_lanes(self) -> None:
        contracts = hala_visualization_2d_relationship_contracts()
        workflow_lanes = {
            item.workflow_id
            for item in contracts.workflow_relationships
            if item.relationship_type == "direct_workflow_service"
        }

        self.assertTrue(
            all(
                isinstance(item, Visualization2DWorkflowRelationshipContract)
                for item in contracts.workflow_relationships
            )
        )
        self.assertEqual(
            workflow_lanes,
            {
                "result_object_modeling_and_expression_boundary_confirmation",
                "data_ingress_and_view_asset_loading",
                "render_strategy_and_graphic_configuration",
            },
        )

    def test_relationship_contracts_preserve_expected_reference_profiles(self) -> None:
        contracts = hala_visualization_2d_relationship_contracts()
        reference_profiles = {item.reference_profile for item in contracts.reference_relationships}

        self.assertTrue(
            all(
                isinstance(item, Visualization2DReferenceRelationshipContract)
                for item in contracts.reference_relationships
            )
        )
        self.assertEqual(
            reference_profiles,
            {
                "matlab_graphics_workflow_reference",
                "mathematica_notebook_visual_explanation_threshold",
                "vtk_visual_result_interpretation_threshold",
            },
        )

    def test_relationship_contracts_preserve_shared_foundation_anti_fork_rules(self) -> None:
        contracts = hala_visualization_2d_relationship_contracts()
        anti_fork_rules = {
            item.foundation_id: item.prohibited_forks
            for item in contracts.shared_foundation_relationships
        }

        self.assertTrue(
            all(
                isinstance(item, Visualization2DSharedFoundationRelationshipContract)
                for item in contracts.shared_foundation_relationships
            )
        )
        self.assertEqual(
            anti_fork_rules,
            {
                "runtime.error_model_and_diagnostic_tags": (
                    "private exception semantics",
                    "private diagnostic labels",
                ),
                "memory.object_pool": (
                    "private cache allocators",
                    "untracked scene pools",
                ),
                "array.tensor_sparse_container": (
                    "private tensor exchange format",
                    "private sparse operator path",
                ),
                "numeric.special_function_core": ("private analytical helper stack",),
                "document_02_backflow_targets": (
                    "topic-private reusable templates",
                    "topic-private benchmark baselines",
                    "topic-private formal object writeback",
                ),
            },
        )

    def test_diagnostic_contracts_freeze_shared_runtime_tags_and_code_profiles(self) -> None:
        contracts = hala_visualization_2d_diagnostic_contracts()
        required_tags = {item.tag_id: item.applies_to for item in contracts.required_diagnostic_tags}
        diagnostic_severities = {item.code: item.severity.value for item in contracts.diagnostic_codes}

        self.assertIsInstance(contracts, Visualization2DDiagnosticContracts)
        self.assertEqual(contracts.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertEqual(contracts.stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertTrue(
            all(
                isinstance(item, Visualization2DDiagnosticTagRequirement)
                for item in contracts.required_diagnostic_tags
            )
        )
        self.assertTrue(
            all(isinstance(item, Visualization2DDiagnosticCode) for item in contracts.diagnostic_codes)
        )
        self.assertEqual(
            required_tags,
            {
                "runtime.error_model": (
                    "chart_object",
                    "result_description_card",
                    "acceptance_report",
                    "workspace_entry",
                ),
                "runtime.diagnostic_tags": (
                    "acceptance_samples",
                    "workflow_bundle",
                    "task_scheduler_entry",
                ),
                "array.tensor_sparse_container": (
                    "series_binding",
                    "scene_cache_package",
                    "acceptance_samples",
                ),
            },
        )
        self.assertEqual(
            contracts.acceptance_sample_required_tags,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
        )
        self.assertEqual(diagnostic_severities["HALA_VIS2D_ACCEPTANCE_GATE_FAILED"], "warning")
        self.assertEqual(diagnostic_severities["HALA_VIS2D_WORKFLOW_BUNDLE_READY"], "info")
        self.assertIn(
            "Use runtime.error_model and runtime.diagnostic_tags instead of private exception semantics.",
            contracts.error_model_rules,
        )

    def test_foundation_asset_validation_summary_contract_matches_frozen_report_payload(self) -> None:
        summary = hala_visualization_2d_foundation_asset_validation_summary_contract()
        raw_summary = hala_visualization_2d_foundation_asset_validation_summary()

        self.assertIsInstance(summary, Visualization2DFoundationAssetValidationSummary)
        self.assertIs(summary, hala_visualization_2d_foundation_asset_validation_summary_contract())
        self.assertIs(summary.stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertIsInstance(summary.missing_assets, Visualization2DFoundationAssetValidationMissingAssets)
        self.assertIsInstance(summary.checks, Visualization2DFoundationAssetValidationChecks)
        self.assertTrue(summary.passed)
        self.assertTrue(summary.checks.bridge_governance_frozen)
        self.assertTrue(summary.checks.formal_objects_frozen)
        self.assertTrue(summary.checks.whole_machine_routes_frozen)
        self.assertTrue(summary.checks.preview_surface_routed)
        self.assertEqual(summary.public_capability_ids[0], "formal_chart_object")
        self.assertEqual(
            summary.formal_object_ids,
            (
                "chart_object",
                "axis_config_table",
                "series_style_archive",
                "result_description_card",
            ),
        )
        self.assertEqual(
            summary.whole_machine_route_ids,
            (
                "desktop_shell.workspace",
                "task_scheduler",
                "project_space",
            ),
        )
        self.assertEqual(summary.preview_surface_id, "native_svg_preview_surface")
        self.assertEqual(
            summary.preview_surface_asset,
            "visual_regression_gallery/plot_preview.svg",
        )
        self.assertEqual(summary.to_dict(), raw_summary)

    def test_frozen_asset_alignment_report_contract_matches_frozen_report_payload(self) -> None:
        report = hala_visualization_2d_frozen_asset_alignment_report_contract()
        raw_report = hala_visualization_2d_frozen_asset_alignment_report()

        self.assertIsInstance(report, Visualization2DFrozenAssetAlignmentReport)
        self.assertIs(report, hala_visualization_2d_frozen_asset_alignment_report_contract())
        self.assertEqual(report.missing_assets, ())
        self.assertEqual(report.unexpected_assets, ())
        self.assertTrue(report.passed)
        self.assertTrue(
            all(isinstance(item, Visualization2DFrozenAssetDriftEntry) for item in report.drifted_assets)
        )
        self.assertIn("visualization_2d_foundation_freeze_manifest", report.aligned_assets)
        self.assertEqual(report.to_dict(), raw_report)

    def test_foundation_freeze_manifest_exposes_typed_formal_object_and_stage_contracts(self) -> None:
        manifest = hala_visualization_2d_foundation_freeze_manifest()
        object_ids = {item.object_id for item in manifest.formal_objects}
        deliverable_ids = {item.deliverable_id for item in manifest.stage_deliverables}

        self.assertIsInstance(manifest, Visualization2DFoundationFreezeManifest)
        self.assertEqual(manifest.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertEqual(manifest.stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertEqual(
            object_ids,
            {
                "chart_object",
                "axis_config_table",
                "series_style_archive",
                "result_description_card",
            },
        )
        self.assertIn("formal_result_description_card", manifest.public_capabilities)
        self.assertIn("foundation_workspace_entry", deliverable_ids)
        self.assertIn("visualization_2d_external_bridge_plan", manifest.asset_files)
        self.assertEqual(
            manifest.formal_governance_assets["external_bridge_plan"],
            "visualization_2d_external_bridge_plan",
        )
        self.assertIn("visualization_2d_workspace_templates", manifest.asset_files)
        self.assertEqual(
            manifest.shared_foundation_alignment["error_model"],
            "runtime.error_model",
        )
        self.assertEqual(
            manifest.workspace_entry_id,
            "workspace_entry.visualization_2d_foundation",
        )

    def test_workspace_templates_expose_typed_preview_and_whole_machine_routes(self) -> None:
        templates = hala_visualization_2d_workspace_templates()
        whole_machine_entry_ids = {item.entry_id for item in templates.whole_machine_entries}
        chart_template = next(
            item
            for item in templates.formal_object_templates
            if item.object_id == "chart_object"
        )
        description_template = next(
            item
            for item in templates.formal_object_templates
            if item.object_id == "result_description_card"
        )
        workflow_bundle_template = next(
            item
            for item in templates.package_templates
            if item.workspace_record_kind == "visualization_2d_workflow_bundle"
        )

        self.assertIsInstance(templates, Visualization2DWorkspaceTemplates)
        self.assertEqual(templates.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertEqual(
            templates.workspace_entry_id,
            "workspace_entry.visualization_2d_foundation",
        )
        self.assertEqual(
            whole_machine_entry_ids,
            {"desktop_shell.workspace", "task_scheduler", "project_space"},
        )
        self.assertIn("diagnostic_tags", chart_template.required_fields)
        self.assertEqual(
            chart_template.runtime_alignment,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ),
        )
        self.assertEqual(
            chart_template.diagnostic_tags,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
        )
        self.assertEqual(
            description_template.explanation_reference_profiles,
            (
                "mathematica_notebook_visual_explanation_threshold",
                "vtk_visual_result_interpretation_threshold",
            ),
        )
        self.assertIn("acceptance_report", workflow_bundle_template.required_fields)
        self.assertEqual(
            templates.preview_surface.asset_path,
            "visual_regression_gallery/plot_preview.svg",
        )

    def test_workspace_template_lookup_helpers_resolve_typed_entries_and_reject_unknown_keys(self) -> None:
        templates = hala_visualization_2d_workspace_templates()
        chart_template = hala_visualization_2d_workspace_formal_object_template("chart_object")
        result_package_template = hala_visualization_2d_workspace_package_template(
            "template.result_object_package.entry"
        )
        workflow_bundle_template = hala_visualization_2d_workspace_package_template(
            workspace_record_kind="visualization_2d_workflow_bundle"
        )
        task_scheduler_route = hala_visualization_2d_whole_machine_route("task_scheduler")

        self.assertIs(
            chart_template,
            next(
                item
                for item in templates.formal_object_templates
                if item.object_id == "chart_object"
            ),
        )
        self.assertEqual(chart_template.template_id, "template.chart_object.core")
        self.assertIs(
            result_package_template,
            next(
                item
                for item in templates.package_templates
                if item.template_id == "template.result_object_package.entry"
            ),
        )
        self.assertIs(
            workflow_bundle_template,
            next(
                item
                for item in templates.package_templates
                if item.workspace_record_kind == "visualization_2d_workflow_bundle"
            ),
        )
        self.assertEqual(
            task_scheduler_route.required_contract_assets,
            (
                "visualization_2d_diagnostic_contracts",
                "visualization_2d_performance_baseline",
            ),
        )
        self.assertIs(
            task_scheduler_route,
            next(
                item
                for item in templates.whole_machine_entries
                if item.entry_id == "task_scheduler"
            ),
        )

        with self.assertRaisesRegex(
            KeyError,
            "missing formal object template: unknown_object",
        ):
            hala_visualization_2d_workspace_formal_object_template("unknown_object")
        with self.assertRaisesRegex(
            KeyError,
            "missing package template: template.unknown.entry",
        ):
            hala_visualization_2d_workspace_package_template("template.unknown.entry")
        with self.assertRaisesRegex(
            KeyError,
            "missing package template for workspace record kind: visualization_2d_unknown_record",
        ):
            hala_visualization_2d_workspace_package_template(
                workspace_record_kind="visualization_2d_unknown_record"
            )
        with self.assertRaisesRegex(
            KeyError,
            "missing whole-machine route: unknown.route",
        ):
            hala_visualization_2d_whole_machine_route("unknown.route")
        with self.assertRaisesRegex(
            ValueError,
            "template_id or workspace_record_kind must be provided",
        ):
            hala_visualization_2d_workspace_package_template()
        with self.assertRaisesRegex(
            ValueError,
            "template_id or workspace_record_kind must be provided",
        ):
            hala_visualization_2d_workspace_package_template(
                "template.result_object_package.entry",
                workspace_record_kind="visualization_2d_result_object_package",
            )

    def test_whole_machine_contract_loaders_are_typed_cached_and_aligned(self) -> None:
        whole_machine = hala_visualization_2d_whole_machine_commitment()
        whole_machine_routes = hala_visualization_2d_whole_machine_routes()
        preview_surface = hala_visualization_2d_preview_surface_contract()
        templates = hala_visualization_2d_workspace_templates()
        readiness = hala_visualization_2d_foundation_readiness()

        self.assertIsInstance(whole_machine, Visualization2DWholeMachineCommitment)
        self.assertIsInstance(preview_surface, Visualization2DPreviewSurfaceContract)
        self.assertTrue(
            all(isinstance(item, Visualization2DWholeMachineRoute) for item in whole_machine_routes)
        )
        self.assertIs(whole_machine, hala_visualization_2d_whole_machine_commitment())
        self.assertIs(whole_machine_routes, hala_visualization_2d_whole_machine_routes())
        self.assertIs(preview_surface, hala_visualization_2d_preview_surface_contract())
        self.assertIs(templates.preview_surface, preview_surface)
        self.assertEqual(
            tuple(item.entry_id for item in whole_machine_routes),
            tuple(item.entry_id for item in templates.whole_machine_entries),
        )
        self.assertEqual(whole_machine.entry_id, templates.workspace_entry_id)
        self.assertIn("visualization_2d_workspace_templates", whole_machine.evidence_assets)
        self.assertEqual(readiness.formal_object_count, len(templates.formal_object_templates))
        self.assertEqual(readiness.whole_machine_route_count, len(whole_machine_routes))
        self.assertTrue(readiness.gate_statuses["whole_machine_routes_frozen"])

    def test_acceptance_sample_lookup_helpers_resolve_public_filters(self) -> None:
        public_sample = hala_visualization_2d_acceptance_sample(
            "vis2d_teaching_sample_case",
            public_only=True,
        )
        internal_sample = hala_visualization_2d_acceptance_sample(
            "vis2d_regression_gallery_case"
        )
        public_package = hala_visualization_2d_acceptance_sample_package(
            public_sample.sample_id,
            public_only=True,
        )
        public_report = hala_visualization_2d_acceptance_sample_report(
            public_sample.sample_id,
            public_only=True,
        )
        public_bundle = hala_visualization_2d_workflow_bundle(
            public_sample.sample_id,
            public_only=True,
        )
        public_pack = hala_visualization_2d_regression_sample_pack(
            public_sample.sample_id,
            public_only=True,
        )

        self.assertIsInstance(public_sample, Visualization2DAcceptanceSample)
        self.assertTrue(public_sample.public_example)
        self.assertFalse(internal_sample.public_example)
        self.assertEqual(public_report.package_id, public_package.package_id)
        self.assertEqual(public_bundle.sample_id, public_sample.sample_id)
        self.assertEqual(
            public_bundle.acceptance_report.package_id,
            public_package.package_id,
        )
        self.assertEqual(public_pack.sample_id, public_sample.sample_id)
        self.assertTrue(public_pack.public)
        self.assertEqual(public_pack.workflow_bundles[0].sample_id, public_sample.sample_id)

    def test_public_filtered_sample_builders_reject_internal_sample_ids(self) -> None:
        with self.assertRaisesRegex(
            KeyError,
            "unknown visualization acceptance sample: unknown.sample",
        ):
            hala_visualization_2d_acceptance_sample("unknown.sample")

        for resolver in (
            lambda: hala_visualization_2d_acceptance_sample(
                "vis2d_regression_gallery_case",
                public_only=True,
            ),
            lambda: hala_visualization_2d_acceptance_sample_package(
                "vis2d_regression_gallery_case",
                public_only=True,
            ),
            lambda: hala_visualization_2d_acceptance_sample_report(
                "vis2d_regression_gallery_case",
                public_only=True,
            ),
            lambda: hala_visualization_2d_workflow_bundle(
                "vis2d_regression_gallery_case",
                public_only=True,
            ),
            lambda: hala_visualization_2d_regression_sample_pack(
                "vis2d_regression_gallery_case",
                public_only=True,
            ),
        ):
            with self.assertRaisesRegex(
                KeyError,
                "unknown public visualization acceptance sample: vis2d_regression_gallery_case",
            ):
                resolver()

    def test_chart_object_freezes_diagnostic_tags_and_template_validation_detects_drift(self) -> None:
        package = hala_visualization_2d_teaching_sample_package()
        scene_cache = hala_visualization_2d_scene_cache_package(
            f"{package.package_id}_scene_cache",
            package,
            render_strategy_id="cpu_reference",
        )
        report = hala_visualization_2d_template_validation_report(
            package,
            scene_cache_package=scene_cache,
        )

        self.assertEqual(
            package.chart_object.diagnostic_tags,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ),
        )
        self.assertTrue(report.passed)

        drifted_package = replace(
            package,
            chart_object=replace(
                package.chart_object,
                diagnostic_tags=("runtime.error_model",),
            ),
        )
        drifted_report = hala_visualization_2d_template_validation_report(
            drifted_package,
            scene_cache_package=scene_cache,
        )

        self.assertFalse(drifted_report.passed)
        self.assertEqual(
            drifted_report.contract_mismatches["chart_object.diagnostic_tags"],
            ("runtime.diagnostic_tags", "array.tensor_sparse_container"),
        )

    def test_template_validation_requires_scene_cache_package_entry(self) -> None:
        package = hala_visualization_2d_teaching_sample_package()

        report = hala_visualization_2d_template_validation_report(package)

        self.assertFalse(report.passed)
        self.assertIn("template.scene_cache_package.entry", report.validated_template_ids)
        self.assertEqual(
            report.missing_fields["scene_cache_package"],
            (
                "cache_id",
                "chart_id",
                "render_strategy_id",
                "allocator_group",
                "object_pool_name",
                "workspace_budget_bytes",
                "integration_targets",
                "diagnostics",
            ),
        )

    def test_template_validation_freezes_result_package_and_scene_cache_integration_contracts(self) -> None:
        package = hala_visualization_2d_teaching_sample_package()
        scene_cache = hala_visualization_2d_scene_cache_package(
            f"{package.package_id}_scene_cache",
            package,
            render_strategy_id="cpu_reference",
        )

        drifted_package = replace(
            package,
            schema_version=0,
            workspace_targets=("desktop_shell.workspace",),
        )
        drifted_scene_cache = replace(
            scene_cache,
            schema_version=0,
            integration_targets=("desktop_shell.workspace",),
        )

        report = hala_visualization_2d_template_validation_report(
            drifted_package,
            scene_cache_package=drifted_scene_cache,
        )

        self.assertFalse(report.passed)
        self.assertEqual(
            report.contract_mismatches["result_object_package.schema_version"],
            (f"expected={package.schema_version}", "actual=0"),
        )
        self.assertEqual(
            report.contract_mismatches["scene_cache_package.schema_version"],
            (f"expected={scene_cache.schema_version}", "actual=0"),
        )
        self.assertEqual(
            report.contract_mismatches["result_object_package.workspace_targets"],
            package.workspace_targets[1:],
        )
        self.assertEqual(
            report.contract_mismatches["scene_cache_package.integration_targets"],
            package.workspace_targets[1:],
        )

    def test_performance_baseline_exposes_typed_profiles_and_hardware_lanes(self) -> None:
        baseline = hala_visualization_2d_performance_baseline()
        profile_ids = {item.sample_id for item in baseline.baseline_profiles}
        lane_ids = {item.lane_id for item in baseline.hardware_evaluation_lanes}

        self.assertIsInstance(baseline, Visualization2DPerformanceBaseline)
        self.assertEqual(baseline.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
        self.assertEqual(baseline.stage, Visualization2DStage.FOUNDATION_FROZEN)
        self.assertTrue(
            all(
                isinstance(item, Visualization2DPerformanceBaselineProfile)
                for item in baseline.baseline_profiles
            )
        )
        self.assertTrue(
            all(
                isinstance(item, Visualization2DHardwareEvaluationLane)
                for item in baseline.hardware_evaluation_lanes
            )
        )
        self.assertEqual(
            profile_ids,
            {
                "vis2d_teaching_sample_case",
                "vis3d_reproduction_slice_case",
                "vis2d_regression_gallery_case",
            },
        )
        self.assertEqual(
            lane_ids,
            {
                "avx2_scientific_plot_primitive_batch",
                "avx512_point_cloud_postprocess_batch",
                "cuda_volume_slice_and_flow_render",
            },
        )
        self.assertTrue(
            all(
                item.current_commitment.value == "internal_validation"
                and item.promotion_stage is Visualization2DStage.PERFORMANCE_CLOSURE
                for item in baseline.hardware_evaluation_lanes
            )
        )
        self.assertIn(
            "Performance wins count only when they improve real user workflows rather than isolated microbenchmarks.",
            baseline.mainline_promotion_policy,
        )

    def test_external_bridge_plan_is_promoted_to_formal_asset_backed_contract(self) -> None:
        bridge_plan = hala_visualization_2d_external_bridge_plan()

        self.assertIsInstance(bridge_plan, Visualization2DExternalBridgePlan)
        self.assertEqual(bridge_plan.bridge_id, "vis2d_native_preview_exit_archive")
        self.assertEqual(bridge_plan.active_bridge, "native_workspace_preview_surface")
        self.assertEqual(
            bridge_plan.exit_conditions,
            (
                "formal_asset_archive_writer_covers_chart_axis_style_description_package",
                "native_svg_preview_covers_public_samples_and_regression_gallery",
                "workspace_preview_surface_replaces_optional_matplotlib_bridge",
            ),
        )
        self.assertIs(bridge_plan.replacement_stage, Visualization2DStage.FIRST_USABLE_CAPABILITY)
        self.assertIs(bridge_plan.commitment, Visualization2DCommitmentLevel.INTERNAL_VALIDATION)
        self.assertEqual(bridge_plan.diagnostics[0].code, "HALA_VIS2D_EXTERNAL_BRIDGE_EXIT_ARCHIVED")

    def test_result_object_archive_emits_template_validation_report(self) -> None:
        package = hala_visualization_2d_teaching_sample_package()
        scene_cache = hala_visualization_2d_scene_cache_package(
            f"{package.package_id}_scene_cache",
            package,
            render_strategy_id="cpu_reference",
        )
        acceptance_report = hala_visualization_2d_acceptance_report(
            package,
            peak_render_time_ms=12.0,
            regression_pass_rate=1.0,
        )

        with tempfile.TemporaryDirectory() as tmp_dir:
            written = hala_visualization_2d_archive_result_object_package(
                tmp_dir,
                package,
                scene_cache_package=scene_cache,
                acceptance_report=acceptance_report,
            )
            report_path = Path(written["template_validation_report"])
            payload = json.loads(report_path.read_text(encoding="utf-8"))

            self.assertTrue(report_path.is_file())
            self.assertEqual(payload["package_id"], package.package_id)
            self.assertTrue(payload["passed"])
            self.assertEqual(
                payload["template_asset"],
                "assets/visualization_2d_workspace_templates.json",
            )

    def test_result_object_archive_requires_scene_cache_package(self) -> None:
        package = hala_visualization_2d_teaching_sample_package()

        with tempfile.TemporaryDirectory() as tmp_dir:
            with self.assertRaisesRegex(
                ValueError,
                "scene cache package",
            ):
                hala_visualization_2d_archive_result_object_package(
                    tmp_dir,
                    package,
                )

    def test_workspace_archive_records_template_validation_report(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            written = hala_visualization_2d_archive_workspace(tmp_dir, public_only=True)
            workspace_records_path = Path(written["workspace_records"])
            workspace_records = json.loads(workspace_records_path.read_text(encoding="utf-8"))
            manifest_path = Path(written["archive_manifest"])
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

            self.assertIn("workspace_surface:template_validation_report", written)
            self.assertTrue(
                Path(written["workspace_surface:template_validation_report"]).is_file()
            )
            self.assertIn("template_validation_report", workspace_records)
            self.assertIn("chart_object", workspace_records)
            self.assertIn("axis_config_table", workspace_records)
            self.assertIn("series_style_archive", workspace_records)
            self.assertIn("result_description_card", workspace_records)
            self.assertEqual(
                workspace_records["template_validation_report"]["kind"],
                "visualization_2d_template_validation_report",
            )
            self.assertEqual(
                workspace_records["chart_object"]["kind"],
                "visualization_2d_chart_object",
            )
            self.assertEqual(
                workspace_records["axis_config_table"]["asset"],
                "render_scene_cache_pack/axis_config_table.json",
            )
            self.assertEqual(
                workspace_records["template_validation_report"]["asset"],
                "validation/template_validation_report.json",
            )
            self.assertEqual(
                manifest["metadata_assets"]["foundation_asset_validation_summary"],
                "foundation_asset_validation_summary.json",
            )
            self.assertEqual(
                manifest["metadata_assets"]["asset_manifest"],
                "asset_manifest.json",
            )
            self.assertEqual(
                manifest["metadata_assets"]["frozen_asset_alignment_report"],
                "frozen_asset_alignment_report.json",
            )

    def test_workspace_surface_record_helpers_promote_archive_surface(self) -> None:
        workspace_entry = hala_visualization_2d_workspace_entry(public_only=True)
        surface_records = hala_visualization_2d_workspace_surface_records(public_only=True)
        chart_record = hala_visualization_2d_workspace_surface_record(
            "chart_object",
            public_only=True,
        )
        validation_record = hala_visualization_2d_workspace_surface_record(
            "template_validation_report",
            public_only=True,
        )
        preview_record = hala_visualization_2d_workspace_surface_record(
            "preview_surface",
            public_only=True,
        )

        self.assertIsInstance(surface_records["chart_object"], Visualization2DWorkspaceSurfaceRecord)
        self.assertEqual(
            chart_record.kind,
            "visualization_2d_chart_object",
        )
        self.assertEqual(
            chart_record.asset,
            "visualization_result_object_pack/chart_object.json",
        )
        self.assertIsInstance(surface_records["template_validation_report"], Visualization2DWorkspaceSurfaceRecord)
        self.assertEqual(
            validation_record.kind,
            "visualization_2d_template_validation_report",
        )
        self.assertEqual(
            validation_record.asset,
            "validation/template_validation_report.json",
        )
        self.assertEqual(preview_record.sample_id, chart_record.sample_id)
        self.assertEqual(preview_record.surface_id, workspace_entry.preview_surface.surface_id)
        self.assertEqual(preview_record.sample_id, validation_record.sample_id)

    def test_workspace_archive_asset_helpers_promote_manifest_maps(self) -> None:
        manifest = hala_visualization_2d_workspace_archive_manifest(public_only=True)
        workspace_assets = hala_visualization_2d_workspace_archive_assets(
            "workspace_assets",
            public_only=True,
        )
        metadata_assets = hala_visualization_2d_workspace_archive_assets(
            "metadata_assets",
            public_only=True,
        )
        workspace_surface_assets = hala_visualization_2d_workspace_archive_assets(
            "workspace_surface_assets",
            public_only=True,
        )
        governance_assets = hala_visualization_2d_workspace_archive_assets(
            "governance_assets",
            public_only=True,
        )
        sample_id = manifest.archived_sample_ids[0]

        self.assertEqual(workspace_assets, dict(manifest.workspace_assets))
        self.assertEqual(metadata_assets, dict(manifest.metadata_assets))
        self.assertEqual(workspace_surface_assets, dict(manifest.workspace_surface_assets))
        self.assertEqual(governance_assets, dict(manifest.governance_assets))
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_assets",
                "workspace_entry",
                public_only=True,
            ),
            "workspace_entry.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_assets",
                "workspace_records",
                public_only=True,
            ),
            "workspace_records.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "metadata_assets",
                "frozen_asset_alignment_report",
                public_only=True,
            ),
            "frozen_asset_alignment_report.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_surface_assets",
                "template_validation_report",
                public_only=True,
            ),
            "validation/template_validation_report.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_surface_assets",
                "result_object_package",
                public_only=True,
            ),
            "visualization_result_object_pack/plot_result_package.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_surface_assets",
                "scene_cache_package",
                public_only=True,
            ),
            "render_scene_cache_pack/plot_scene_cache.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_surface_assets",
                "preview_surface",
                public_only=True,
            ),
            "visual_regression_gallery/plot_preview.svg",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "workflow_bundle_assets",
                sample_id,
                public_only=True,
            ),
            f"workflow_bundles/{sample_id}.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "sample_pack_assets",
                sample_id,
                public_only=True,
            ),
            f"sample_packs/{sample_id}.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "sample_archive_roots",
                sample_id,
                public_only=True,
            ),
            f"samples/{sample_id}",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "governance_assets",
                "visualization_2d_external_bridge_plan",
                public_only=True,
            ),
            "assets/visualization_2d_external_bridge_plan.json",
        )
        self.assertEqual(
            hala_visualization_2d_workspace_archive_asset(
                "governance_assets",
                "visualization_2d_workspace_templates",
                public_only=True,
            ),
            "assets/visualization_2d_workspace_templates.json",
        )
        with self.assertRaisesRegex(
            KeyError,
            "missing asset group: unknown_assets",
        ):
            hala_visualization_2d_workspace_archive_assets("unknown_assets")  # type: ignore[arg-type]
        with self.assertRaisesRegex(
            KeyError,
            "missing metadata_assets entry: unknown_asset",
        ):
            hala_visualization_2d_workspace_archive_asset(
                "metadata_assets",
                "unknown_asset",
                public_only=True,
            )

    def test_workspace_archive_manifest_helper_matches_written_archive(self) -> None:
        manifest = hala_visualization_2d_workspace_archive_manifest(public_only=True)

        with tempfile.TemporaryDirectory() as tmp_dir:
            written = hala_visualization_2d_archive_workspace(tmp_dir, public_only=True)
            payload = json.loads(
                Path(written["archive_manifest"]).read_text(encoding="utf-8")
            )

        self.assertIsInstance(manifest, Visualization2DWorkspaceArchiveManifest)
        self.assertEqual(manifest.metadata_assets["asset_manifest"], "asset_manifest.json")
        self.assertEqual(
            manifest.metadata_assets["view_asset_load_plan"],
            "data_ingress/view_asset_load_plan.json",
        )
        self.assertEqual(payload, manifest.to_dict())

    def test_view_asset_load_plan_promotes_data_ingress_routes(self) -> None:
        plan = hala_visualization_2d_view_asset_load_plan(public_only=True)
        manifest = hala_visualization_2d_workspace_archive_manifest(public_only=True)
        entries = {entry.asset_id: entry for entry in plan.load_entries}

        self.assertIsInstance(plan, Visualization2DViewAssetLoadPlan)
        self.assertTrue(plan.passed)
        self.assertEqual(plan.missing_required_asset_ids, ())
        self.assertEqual(
            plan.required_asset_ids,
            (
                "chart_object",
                "axis_config_table",
                "series_style_archive",
                "result_description_card",
                "result_object_package",
                "scene_cache_package",
                "template_validation_report",
                "preview_surface",
            ),
        )
        self.assertEqual(
            entries["chart_object"].asset_path,
            manifest.workspace_surface_assets["chart_object"],
        )
        self.assertEqual(
            entries["template_validation_report"].workspace_record_kind,
            "visualization_2d_template_validation_report",
        )
        self.assertEqual(
            entries["preview_surface"].surface_id,
            "native_svg_preview_surface",
        )
        self.assertEqual(
            plan.diagnostics[0].code,
            "HALA_VIS2D_VIEW_ASSET_LOAD_PLAN_READY",
        )

    def test_export_workspace_surface_helpers_forward_archive_surface(self) -> None:
        surface_records = workspace_surface_records(public_only=True)
        preview_record = workspace_surface_record("preview_surface", public_only=True)

        self.assertEqual(
            surface_records,
            hala_visualization_2d_workspace_surface_records(public_only=True),
        )
        self.assertIsInstance(preview_record, Visualization2DWorkspaceSurfaceRecord)
        self.assertIs(
            preview_record,
            hala_visualization_2d_workspace_surface_record(
                "preview_surface",
                public_only=True,
            ),
        )
        self.assertEqual(
            preview_record.asset,
            "visual_regression_gallery/plot_preview.svg",
        )

    def test_export_workspace_archive_helpers_forward_typed_queries(self) -> None:
        manifest = workspace_archive_manifest(public_only=True)

        self.assertIsInstance(manifest, Visualization2DWorkspaceArchiveManifest)
        self.assertIs(
            manifest,
            hala_visualization_2d_workspace_archive_manifest(public_only=True),
        )
        self.assertIs(
            workspace_archive_manifest(),
            hala_visualization_2d_workspace_archive_manifest(),
        )
        self.assertEqual(
            workspace_archive_assets("workspace_assets", public_only=True),
            hala_visualization_2d_workspace_archive_assets(
                "workspace_assets",
                public_only=True,
            ),
        )
        self.assertEqual(
            workspace_archive_assets("governance_assets", public_only=True),
            hala_visualization_2d_workspace_archive_assets(
                "governance_assets",
                public_only=True,
            ),
        )
        self.assertEqual(
            workspace_archive_asset(
                "workspace_assets",
                "workspace_entry",
                public_only=True,
            ),
            "workspace_entry.json",
        )
        self.assertEqual(
            workspace_archive_asset(
                "governance_assets",
                "visualization_2d_workspace_templates",
                public_only=True,
            ),
            "assets/visualization_2d_workspace_templates.json",
        )

    def test_top_level_facade_freezes_workspace_archive_helpers_as_public_api(self) -> None:
        expected_public_helpers = (
            "workspace_surface_records",
            "workspace_surface_record",
            "workspace_archive_manifest",
            "workspace_archive_assets",
            "workspace_archive_asset",
            "view_asset_load_plan",
        )

        for helper_name in expected_public_helpers:
            self.assertIn(helper_name, visualization_module.__all__)

        self.assertEqual(
            visualization_module.workspace_surface_records(public_only=True),
            hala_visualization_2d_workspace_surface_records(public_only=True),
        )
        self.assertEqual(
            visualization_module.workspace_surface_record(
                "preview_surface",
                public_only=True,
            ),
            hala_visualization_2d_workspace_surface_record(
                "preview_surface",
                public_only=True,
            ),
        )
        self.assertIs(
            visualization_module.workspace_archive_manifest(public_only=True),
            hala_visualization_2d_workspace_archive_manifest(public_only=True),
        )
        self.assertEqual(
            visualization_module.workspace_archive_assets(
                "workspace_surface_assets",
                public_only=True,
            ),
            hala_visualization_2d_workspace_archive_assets(
                "workspace_surface_assets",
                public_only=True,
            ),
        )
        self.assertEqual(
            visualization_module.workspace_archive_asset(
                "workspace_surface_assets",
                "preview_surface",
                public_only=True,
            ),
            "visual_regression_gallery/plot_preview.svg",
        )
        self.assertIs(
            visualization_module.view_asset_load_plan(public_only=True),
            hala_visualization_2d_view_asset_load_plan(public_only=True),
        )
        self.assertIs(
            export_view_asset_load_plan(public_only=True),
            hala_visualization_2d_view_asset_load_plan(public_only=True),
        )

    def test_export_and_package_aliases_forward_typed_foundation_reports(self) -> None:
        summary = export_foundation_asset_validation_summary()
        report = export_frozen_asset_alignment_report()

        self.assertIsInstance(summary, Visualization2DFoundationAssetValidationSummary)
        self.assertIsInstance(report, Visualization2DFrozenAssetAlignmentReport)
        self.assertIs(
            summary,
            hala_visualization_2d_foundation_asset_validation_summary_contract(),
        )
        self.assertIs(
            report,
            hala_visualization_2d_frozen_asset_alignment_report_contract(),
        )
        self.assertIs(summary, foundation_asset_validation_summary_alias())
        self.assertIs(report, frozen_asset_alignment_report_alias())

    def test_export_archive_wrappers_match_foundation_and_workspace_writers(self) -> None:
        with tempfile.TemporaryDirectory() as export_dir, tempfile.TemporaryDirectory() as direct_dir:
            exported_foundation = archive_visualization_foundation(export_dir)
            direct_foundation = hala_visualization_2d_archive_foundation(direct_dir)

            self.assertEqual(set(exported_foundation), set(direct_foundation))
            self.assertEqual(
                json.loads(Path(exported_foundation["archive_manifest"]).read_text(encoding="utf-8")),
                json.loads(Path(direct_foundation["archive_manifest"]).read_text(encoding="utf-8")),
            )

        with tempfile.TemporaryDirectory() as export_dir, tempfile.TemporaryDirectory() as direct_dir:
            exported_workspace = archive_visualization_workspace(export_dir, public_only=True)
            direct_workspace = hala_visualization_2d_archive_workspace(
                direct_dir,
                public_only=True,
            )

            self.assertEqual(set(exported_workspace), set(direct_workspace))
            self.assertEqual(
                json.loads(Path(exported_workspace["archive_manifest"]).read_text(encoding="utf-8")),
                json.loads(Path(direct_workspace["archive_manifest"]).read_text(encoding="utf-8")),
            )

    def test_export_archive_package_resolves_sample_id_companion_assets(self) -> None:
        sample_id = "vis2d_teaching_sample_case"

        with tempfile.TemporaryDirectory() as tmp_dir:
            written = archive_visualization_package(tmp_dir, sample_id)
            package_payload = json.loads(
                Path(written["plot_result_package"]).read_text(encoding="utf-8")
            )
            scene_cache_payload = json.loads(
                Path(written["plot_scene_cache"]).read_text(encoding="utf-8")
            )
            acceptance_report_payload = json.loads(
                Path(written["acceptance_report"]).read_text(encoding="utf-8")
            )
            template_validation_payload = json.loads(
                Path(written["template_validation_report"]).read_text(encoding="utf-8")
            )

            self.assertEqual(
                scene_cache_payload["chart_id"],
                package_payload["chart_object"]["chart_id"],
            )
            self.assertEqual(
                scene_cache_payload["render_strategy_id"],
                hala_visualization_2d_acceptance_sample(sample_id).render_strategy_id,
            )
            self.assertEqual(
                acceptance_report_payload["package_id"],
                package_payload["package_id"],
            )
            self.assertEqual(
                acceptance_report_payload["version_tag"],
                HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            )
            self.assertTrue(template_validation_payload["passed"])

    def test_foundation_archive_emits_manifest_for_reuse(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            written = hala_visualization_2d_archive_foundation(tmp_dir)
            manifest_path = Path(written["archive_manifest"])
            payload = json.loads(manifest_path.read_text(encoding="utf-8"))
            foundation_validation_path = Path(written["foundation_asset_validation_summary"])
            foundation_validation = json.loads(
                foundation_validation_path.read_text(encoding="utf-8")
            )
            alignment_report_path = Path(written["frozen_asset_alignment_report"])
            alignment_report = json.loads(alignment_report_path.read_text(encoding="utf-8"))

            self.assertTrue(manifest_path.is_file())
            self.assertTrue(foundation_validation_path.is_file())
            self.assertTrue(alignment_report_path.is_file())
            self.assertEqual(payload["version_tag"], HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG)
            self.assertEqual(payload["stage"], Visualization2DStage.FOUNDATION_FROZEN.value)
            self.assertEqual(
                payload["governance_assets"]["visualization_2d_external_bridge_plan"],
                "assets/visualization_2d_external_bridge_plan.json",
            )
            self.assertEqual(
                payload["governance_assets"]["visualization_2d_workspace_templates"],
                "assets/visualization_2d_workspace_templates.json",
            )
            self.assertEqual(
                payload["metadata_assets"]["foundation_readiness"],
                "foundation_readiness.json",
            )
            self.assertEqual(
                payload["metadata_assets"]["foundation_asset_validation_summary"],
                "foundation_asset_validation_summary.json",
            )
            self.assertEqual(
                payload["metadata_assets"]["frozen_asset_alignment_report"],
                "frozen_asset_alignment_report.json",
            )
            self.assertEqual(
                payload["metadata_assets"]["phase_progression"],
                "phase_progression.json",
            )
            self.assertEqual(
                payload["metadata_assets"]["first_usable_readiness_report"],
                "first_usable_readiness_report.json",
            )
            self.assertTrue(foundation_validation["passed"])
            self.assertTrue(alignment_report["passed"])


if __name__ == "__main__":
    unittest.main()
