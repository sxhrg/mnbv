from types import SimpleNamespace
import unittest
from unittest.mock import patch
import warnings

warnings.filterwarnings(
    "ignore",
    category=RuntimeWarning,
    module=r"hala\.backends\._clib",
)

import hala.geometry as geometry_package  # noqa: E402
import hala.geometry.crs_foundation as crs_module  # noqa: E402
from hala.geometry.crs_foundation import (  # noqa: E402
    CrsCartesianPoint,
    CrsCommitment,
    CrsFoundationStage,
    CrsSevenParameterTransform,
    crs_acceptance_gate_format,
    crs_acceptance_gate_lookup,
    crs_acceptance_report_format,
    crs_acceptance_report_record,
    crs_asset,
    crs_asset_manifest,
    crs_asset_names,
    crs_archive_record_format,
    crs_archive_record_lookup,
    crs_asset_snapshot_format,
    crs_asset_snapshot_record_lookup,
    crs_backend_report,
    crs_bridge_plans,
    crs_bridge_plan_format,
    crs_bridge_plan_lookup,
    crs_bridge_plan_record_lookup,
    crs_capability_boundary_format,
    crs_capability_boundary_lookup,
    crs_capability_boundary_records,
    crs_capability_format,
    crs_capability_commitment_split,
    crs_capability_lookup,
    crs_capability_record_lookup,
    crs_execution_chain_format,
    crs_execution_chain_record_lookup,
    crs_execution_chain_record_for_route,
    crs_execution_chain_records_for_workflow,
    crs_fast_path_probe,
    crs_format_route_format,
    crs_format_route_lookup,
    crs_format_routes_for_workflow,
    crs_formal_object_format,
    crs_formal_object_lookup,
    crs_formal_object_record_lookup,
    crs_foundation_asset_document,
    crs_foundation_asset_document_read,
    crs_foundation_asset_documents,
    crs_foundation_packet_format,
    crs_foundation_packet_record,
    crs_freeze_readiness_report,
    crs_freeze_readiness_report_format,
    crs_freeze_summary,
    crs_freeze_summary_format,
    crs_geodesic_forward,
    crs_geodesic_forward_format,
    crs_geodesic_inverse,
    crs_geodesic_inverse_format,
    crs_grid_correction_apply,
    crs_grid_correction_grid_lookup,
    crs_grid_correction_result_format,
    crs_promotion_plan_for_capability,
    crs_promotion_plan_format,
    crs_promotion_plans,
    crs_promotion_plan_record_for_capability,
    crs_promotion_plan_record_lookup,
    crs_promotion_readiness_for_capability,
    crs_promotion_readiness_format,
    crs_promotion_readiness_lookup,
    crs_public_sample_format,
    crs_public_sample_lookup,
    crs_public_sample_record_lookup,
    crs_projection_trace_build_for_task_sheet,
    crs_projection_trace_format,
    crs_reference_relation_format,
    crs_reference_relation_lookup,
    crs_reference_relation_record_lookup,
    crs_remote_sensing_task_sheet_format,
    crs_remote_sensing_task_sheet_record_lookup,
    crs_registry_compare,
    crs_registry_diff_format,
    crs_registry_entry_format,
    crs_registry_entry_record_lookup,
    crs_seven_parameter_apply,
    crs_seven_parameter_result_format,
    crs_shared_reuse_point_format,
    crs_shared_reuse_point_lookup,
    crs_shared_reuse_point_record_lookup,
    crs_stage_delivery_format,
    crs_stage_delivery_lookup,
    crs_stage_delivery_record_lookup,
    crs_surface_packet,
    crs_survey_area_template_format,
    crs_survey_area_template_record_lookup,
    crs_temporal_reference_contract_format,
    crs_temporal_reference_contract_lookup,
    crs_task_trace_report,
    crs_task_trace_report_format,
    crs_task_trace_reports_for_workflow,
    crs_workflow_asset_bundle,
    crs_workflow_asset_bundle_format,
    crs_workflow_contract_format,
    crs_workflow_contract_lookup,
    crs_workflow_contract_record_lookup,
    crs_workflow_freeze_record_lookup,
    crs_workflow_freeze_record_format,
    crs_workflow_freeze_records,
    crs_workspace_asset_format,
    crs_workspace_assets_for_workflow,
    crs_workspace_coverage,
    crs_workspace_coverage_format,
    crs_workspace_entry_format,
    crs_workspace_entry_record,
)
from hala.geometry import (  # noqa: E402
    crs_acceptance_gate_format as package_crs_acceptance_gate_format,
    crs_acceptance_report_format as package_crs_acceptance_report_format,
    crs_archive_record_format as package_crs_archive_record_format,
    crs_asset_snapshot_format as package_crs_asset_snapshot_format,
    crs_asset_snapshot_record_lookup as package_crs_asset_snapshot_record_lookup,
    crs_bridge_plan_format as package_crs_bridge_plan_format,
    crs_bridge_plan_record_lookup as package_crs_bridge_plan_record_lookup,
    crs_capability_boundary_format as package_crs_capability_boundary_format,
    crs_capability_format as package_crs_capability_format,
    crs_capability_record_lookup as package_crs_capability_record_lookup,
    crs_execution_chain_format as package_crs_execution_chain_format,
    crs_execution_chain_records_for_workflow as package_crs_execution_chain_records_for_workflow,
    crs_format_route_format as package_crs_format_route_format,
    crs_format_routes_for_workflow as package_crs_format_routes_for_workflow,
    crs_formal_object_format as package_crs_formal_object_format,
    crs_formal_object_record_lookup as package_crs_formal_object_record_lookup,
    crs_foundation_asset_document as package_crs_foundation_asset_document,
    crs_foundation_asset_document_read as package_crs_foundation_asset_document_read,
    crs_foundation_asset_documents as package_crs_foundation_asset_documents,
    crs_foundation_packet_format as package_crs_foundation_packet_format,
    crs_freeze_readiness_report_format as package_crs_freeze_readiness_report_format,
    crs_freeze_summary_format as package_crs_freeze_summary_format,
    crs_geodesic_forward_format as package_crs_geodesic_forward_format,
    crs_geodesic_inverse_format as package_crs_geodesic_inverse_format,
    crs_grid_correction_result_format as package_crs_grid_correction_result_format,
    crs_promotion_plan_for_capability as package_crs_promotion_plan_for_capability,
    crs_promotion_plan_format as package_crs_promotion_plan_format,
    crs_promotion_plan_record_for_capability as package_crs_promotion_plan_record_for_capability,
    crs_promotion_readiness_format as package_crs_promotion_readiness_format,
    crs_public_sample_format as package_crs_public_sample_format,
    crs_public_sample_record_lookup as package_crs_public_sample_record_lookup,
    crs_projection_trace_format as package_crs_projection_trace_format,
    crs_reference_relation_format as package_crs_reference_relation_format,
    crs_reference_relation_record_lookup as package_crs_reference_relation_record_lookup,
    crs_remote_sensing_task_sheet_format as package_crs_remote_sensing_task_sheet_format,
    crs_registry_diff_format as package_crs_registry_diff_format,
    crs_registry_entry_format as package_crs_registry_entry_format,
    crs_seven_parameter_result_format as package_crs_seven_parameter_result_format,
    crs_shared_reuse_point_format as package_crs_shared_reuse_point_format,
    crs_shared_reuse_point_record_lookup as package_crs_shared_reuse_point_record_lookup,
    crs_stage_delivery_format as package_crs_stage_delivery_format,
    crs_stage_delivery_record_lookup as package_crs_stage_delivery_record_lookup,
    crs_survey_area_template_format as package_crs_survey_area_template_format,
    crs_temporal_reference_contract_format as package_crs_temporal_reference_contract_format,
    crs_task_trace_report_format as package_crs_task_trace_report_format,
    crs_task_trace_reports_for_workflow as package_crs_task_trace_reports_for_workflow,
    crs_workflow_asset_bundle_format as package_crs_workflow_asset_bundle_format,
    crs_workflow_contract_format as package_crs_workflow_contract_format,
    crs_workflow_contract_record_lookup as package_crs_workflow_contract_record_lookup,
    crs_workflow_freeze_record_format as package_crs_workflow_freeze_record_format,
    crs_workflow_freeze_record_lookup as package_crs_workflow_freeze_record_lookup,
    crs_workspace_asset_format as package_crs_workspace_asset_format,
    crs_workspace_coverage_format as package_crs_workspace_coverage_format,
    crs_workspace_entry_format as package_crs_workspace_entry_format,
)


class CrsFoundationFreezeRegressionTests(unittest.TestCase):
    def test_geodesic_result_formatters_freeze_native_text_contract(self) -> None:
        inverse_result = crs_geodesic_inverse(
            "EPSG:4490",
            39.9042,
            116.4074,
            31.2304,
            121.4737,
        )
        forward_result = crs_geodesic_forward(
            "EPSG:4490",
            39.9042,
            116.4074,
            inverse_result.forward_azimuth_deg,
            inverse_result.distance_m,
        )

        inverse_text = crs_geodesic_inverse_format(inverse_result)
        forward_text = crs_geodesic_forward_format(forward_result)

        self.assertEqual(package_crs_geodesic_inverse_format(inverse_result), inverse_text)
        self.assertEqual(package_crs_geodesic_forward_format(forward_result), forward_text)
        self.assertEqual(
            inverse_text,
            "".join(
                (
                    f"crs_id={inverse_result.crs_id}\n",
                    f"ellipsoid_id={inverse_result.ellipsoid_id}\n",
                    f"distance_m={inverse_result.distance_m:.6f}\n",
                    f"forward_azimuth_deg={inverse_result.forward_azimuth_deg:.12f}\n",
                    f"reverse_azimuth_deg={inverse_result.reverse_azimuth_deg:.12f}\n",
                    f"iteration_count={inverse_result.iteration_count}\n",
                    f"converged={int(inverse_result.converged)}\n",
                    f"residual={inverse_result.residual:.12e}\n",
                    f"diagnostic_tag={inverse_result.diagnostic_tag}\n",
                )
            ),
        )
        self.assertEqual(
            forward_text,
            "".join(
                (
                    f"crs_id={forward_result.crs_id}\n",
                    f"ellipsoid_id={forward_result.ellipsoid_id}\n",
                    f"end_latitude_deg={forward_result.end_latitude_deg:.12f}\n",
                    f"end_longitude_deg={forward_result.end_longitude_deg:.12f}\n",
                    f"end_azimuth_deg={forward_result.end_azimuth_deg:.12f}\n",
                    f"iteration_count={forward_result.iteration_count}\n",
                    f"converged={int(forward_result.converged)}\n",
                    f"residual={forward_result.residual:.12e}\n",
                    f"diagnostic_tag={forward_result.diagnostic_tag}\n",
                )
            ),
        )
        self.assertIn("crs_geodesic_inverse_format", geometry_package.__all__)
        self.assertIn("crs_geodesic_forward_format", geometry_package.__all__)

    def test_transform_and_grid_result_formatters_freeze_execution_output_contract(self) -> None:
        transform = CrsSevenParameterTransform(
            transform_id="cgcs2000_alignment_probe",
            translation_x_m=1.2,
            translation_y_m=-2.4,
            translation_z_m=3.5,
            rotation_x_arcsec=0.5,
            rotation_y_arcsec=-0.25,
            rotation_z_arcsec=1.0,
            scale_ppm=2.0,
            diagnostic_tag="crs.transform.seven_parameter",
        )
        transform_result = crs_seven_parameter_apply(
            transform,
            CrsCartesianPoint(1000.0, 2000.0, 50.0),
        )
        grid = crs_grid_correction_grid_lookup("grid_correction_internal_validation_probe")
        self.assertIsNotNone(grid)
        assert grid is not None
        grid_result = crs_grid_correction_apply(
            grid,
            CrsCartesianPoint(500250.0, 4200750.0, 120.0),
        )

        transform_text = crs_seven_parameter_result_format(transform_result)
        grid_text = crs_grid_correction_result_format(grid_result)

        self.assertEqual(
            package_crs_seven_parameter_result_format(transform_result),
            transform_text,
        )
        self.assertEqual(
            package_crs_grid_correction_result_format(grid_result),
            grid_text,
        )
        self.assertEqual(
            transform_text,
            "".join(
                (
                    f"transform_id={transform_result.transform_id}\n",
                    f"scale_factor={transform_result.scale_factor:.12f}\n",
                    f"x_m={transform_result.output_point.x_m:.12f}\n",
                    f"y_m={transform_result.output_point.y_m:.12f}\n",
                    f"z_m={transform_result.output_point.z_m:.12f}\n",
                    f"diagnostic_tag={transform_result.diagnostic_tag}\n",
                )
            ),
        )
        self.assertEqual(
            grid_text,
            "".join(
                (
                    f"grid_id={grid_result.grid_id}\n",
                    f"input_x_m={grid_result.input_point.x_m:.12f}\n",
                    f"input_y_m={grid_result.input_point.y_m:.12f}\n",
                    f"input_z_m={grid_result.input_point.z_m:.12f}\n",
                    f"offset_x_m={grid_result.offset_x_m:.12f}\n",
                    f"offset_y_m={grid_result.offset_y_m:.12f}\n",
                    f"offset_z_m={grid_result.offset_z_m:.12f}\n",
                    f"output_x_m={grid_result.output_point.x_m:.12f}\n",
                    f"output_y_m={grid_result.output_point.y_m:.12f}\n",
                    f"output_z_m={grid_result.output_point.z_m:.12f}\n",
                    f"normalized_column={grid_result.normalized_column:.12f}\n",
                    f"normalized_row={grid_result.normalized_row:.12f}\n",
                    f"cell_column={grid_result.cell_column}\n",
                    f"cell_row={grid_result.cell_row}\n",
                    f"interpolation_method={grid_result.interpolation_method}\n",
                    f"diagnostic_tag={grid_result.diagnostic_tag}\n",
                )
            ),
        )
        self.assertIn("crs_seven_parameter_result_format", geometry_package.__all__)
        self.assertIn("crs_grid_correction_result_format", geometry_package.__all__)

    def test_projection_trace_formatter_freezes_diagnostic_output_contract(self) -> None:
        trace = crs_projection_trace_build_for_task_sheet("rs_urban_road_network_update")
        trace_text = crs_projection_trace_format(trace)

        self.assertEqual(package_crs_projection_trace_format(trace), trace_text)
        self.assertIn(f"source_crs_id={trace.source_crs_id}\n", trace_text)
        self.assertIn(f"target_crs_id={trace.target_crs_id}\n", trace_text)
        self.assertIn(f"workflow_id={trace.workflow_id}\n", trace_text)
        self.assertIn(f"task_sheet_id={trace.task_sheet_id}\n", trace_text)
        self.assertIn(f"baseline_group={trace.baseline_group}\n", trace_text)
        self.assertIn(f"source_pipeline={trace.source_pipeline}\n", trace_text)
        self.assertIn(f"target_pipeline={trace.target_pipeline}\n", trace_text)
        self.assertIn(f"evidence_asset={trace.evidence_asset}\n", trace_text)
        self.assertIn(f"diagnostic_tag={trace.diagnostic_tag}\n", trace_text)
        self.assertIn(f"step_count={trace.step_count}\n", trace_text)
        self.assertIn(f"uses_geodesic={int(trace.uses_geodesic)}\n", trace_text)
        self.assertIn(
            f"uses_seven_parameter={int(trace.uses_seven_parameter)}\n",
            trace_text,
        )
        self.assertIn(
            f"uses_grid_correction={int(trace.uses_grid_correction)}\n",
            trace_text,
        )
        self.assertIn(f"uses_projection={int(trace.uses_projection)}\n", trace_text)
        self.assertIn(
            f"public_mainline_ready={int(trace.public_mainline_ready)}\n",
            trace_text,
        )
        self.assertIn("crs.pipeline.seven_parameter", trace_text)
        self.assertIn("crs_projection_trace_format", geometry_package.__all__)

    def test_surface_backend_report_freezes_complete_probe_contract(self) -> None:
        probe = crs_fast_path_probe()
        packet = crs_surface_packet()
        report = crs_backend_report()

        self.assertEqual(geometry_package.crs_fast_path_probe(), probe)
        self.assertEqual(geometry_package.crs_backend_report(), report)

        packet_dict = packet.to_dict()
        self.assertEqual(geometry_package.crs_surface_packet().to_dict(), packet_dict)
        self.assertEqual(packet_dict["surface"], "geometry-crs")
        self.assertEqual(tuple(packet_dict["operations"]), tuple(probe.keys()))
        self.assertTrue(all(isinstance(value, bool) for value in probe.values()))

        self.assertEqual(report["public_surface_module"], "hala.geometry")
        self.assertEqual(report["surface_packet"], packet_dict)
        self.assertEqual(report["fast_path_probe"], probe)
        self.assertEqual(
            report["accelerated_operations"],
            tuple(operation for operation in packet_dict["operations"] if probe[operation]),
        )
        self.assertEqual(
            report["python_only_operations"],
            tuple(operation for operation in packet_dict["operations"] if not probe[operation]),
        )
        self.assertEqual(
            report["python_fallback_contract"],
            "per_operation_try_native_then_delegate_to_python",
        )

        for operation in (
            "crs_workspace_entry_format",
            "crs_remote_sensing_task_sheet_format",
            "crs_format_routes_for_workflow",
            "crs_task_trace_reports_for_workflow",
            "crs_execution_chain_format",
            "crs_execution_chain_records_for_workflow",
            "crs_execution_chain_record_for_route",
            "crs_promotion_readiness_format",
            "crs_workflow_asset_bundle_format",
        ):
            self.assertIn(operation, probe)
            if probe[operation]:
                self.assertIn(operation, report["accelerated_operations"])
                self.assertNotIn(operation, report["python_only_operations"])
            else:
                self.assertIn(operation, report["python_only_operations"])

    def test_surface_backend_probe_marks_native_route_chain_lookup_when_available(self) -> None:
        fake_lib = SimpleNamespace(
            hala_gis_crs_execution_chain_lookup_for_route=object(),
        )

        with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
            probe = crs_fast_path_probe()
            report = crs_backend_report()

        self.assertIn("crs_execution_chain_record_for_route", probe)
        self.assertTrue(probe["crs_execution_chain_record_for_route"])
        self.assertIn(
            "crs_execution_chain_record_for_route",
            report["accelerated_operations"],
        )
        self.assertNotIn(
            "crs_execution_chain_record_for_route",
            report["python_only_operations"],
        )

    def test_surface_backend_probe_marks_native_workflow_chain_views_when_available(self) -> None:
        fake_lib = SimpleNamespace(
            hala_gis_crs_format_route_count_for_workflow=object(),
            hala_gis_crs_format_route_get_for_workflow=object(),
            hala_gis_crs_task_trace_report_count_for_workflow=object(),
            hala_gis_crs_task_trace_report_get_for_workflow=object(),
            hala_gis_crs_execution_chain_count_for_workflow=object(),
            hala_gis_crs_execution_chain_get_for_workflow=object(),
        )

        with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
            probe = crs_fast_path_probe()
            report = crs_backend_report()

        self.assertIn("crs_format_routes_for_workflow", probe)
        self.assertTrue(probe["crs_format_routes_for_workflow"])
        self.assertIn(
            "crs_format_routes_for_workflow",
            report["accelerated_operations"],
        )
        self.assertNotIn(
            "crs_format_routes_for_workflow",
            report["python_only_operations"],
        )
        self.assertIn("crs_task_trace_reports_for_workflow", probe)
        self.assertTrue(probe["crs_task_trace_reports_for_workflow"])
        self.assertIn(
            "crs_task_trace_reports_for_workflow",
            report["accelerated_operations"],
        )
        self.assertNotIn(
            "crs_task_trace_reports_for_workflow",
            report["python_only_operations"],
        )
        self.assertIn("crs_execution_chain_records_for_workflow", probe)
        self.assertTrue(probe["crs_execution_chain_records_for_workflow"])
        self.assertIn(
            "crs_execution_chain_records_for_workflow",
            report["accelerated_operations"],
        )
        self.assertNotIn(
            "crs_execution_chain_records_for_workflow",
            report["python_only_operations"],
        )

    def test_surface_backend_probe_marks_native_formatter_exports_when_available(self) -> None:
        fake_lib = SimpleNamespace(
            hala_gis_crs_workspace_entry_format=object(),
            hala_gis_crs_remote_task_sheet_format=object(),
            hala_gis_crs_execution_chain_format=object(),
            hala_gis_crs_projection_trace_format=object(),
            hala_gis_crs_promotion_readiness_format=object(),
            hala_gis_crs_workflow_asset_bundle_format=object(),
        )

        with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
            probe = crs_fast_path_probe()
            report = crs_backend_report()

        for operation in (
            "crs_workspace_entry_format",
            "crs_remote_sensing_task_sheet_format",
            "crs_execution_chain_format",
            "crs_projection_trace_format",
            "crs_promotion_readiness_format",
            "crs_workflow_asset_bundle_format",
        ):
            self.assertTrue(probe[operation])
            self.assertIn(operation, report["accelerated_operations"])
            self.assertNotIn(operation, report["python_only_operations"])

    def test_surface_backend_probe_marks_native_workflow_asset_query_when_available(self) -> None:
        fake_lib = SimpleNamespace(
            hala_gis_crs_workflow_asset_count=object(),
            hala_gis_crs_workflow_asset_get=object(),
        )

        with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
            probe = crs_fast_path_probe()
            report = crs_backend_report()

        self.assertIn("crs_workspace_assets_for_workflow", probe)
        self.assertTrue(probe["crs_workspace_assets_for_workflow"])
        self.assertIn("crs_workspace_assets_for_workflow", report["accelerated_operations"])
        self.assertNotIn("crs_workspace_assets_for_workflow", report["python_only_operations"])

    def test_formatters_prefer_native_text_when_available(self) -> None:
        workspace_entry = crs_workspace_entry_record()
        task_sheet = crs_remote_sensing_task_sheet_record_lookup("rs_urban_road_network_update")
        chain = crs_execution_chain_record_lookup("seven_parameter_urban_navigation_alignment")
        readiness = crs_promotion_readiness_lookup("promote_grid_correction_chain")
        bundle = crs_workflow_asset_bundle("remote_sensing_preprocessing_and_thematic_interpretation")

        self.assertIsNotNone(workspace_entry)
        self.assertIsNotNone(task_sheet)
        self.assertIsNotNone(chain)
        self.assertIsNotNone(readiness)
        self.assertIsNotNone(bundle)

        assert workspace_entry is not None
        assert task_sheet is not None
        assert chain is not None
        assert readiness is not None
        assert bundle is not None

        with patch(
            "hala.geometry.crs_foundation._native_crs_workspace_entry_format",
            return_value="native-workspace-entry\n",
        ):
            self.assertEqual(
                crs_workspace_entry_format(workspace_entry),
                "native-workspace-entry\n",
            )
        with patch(
            "hala.geometry.crs_foundation._native_crs_remote_task_sheet_format",
            return_value="native-remote-task-sheet\n",
        ):
            self.assertEqual(
                crs_remote_sensing_task_sheet_format(task_sheet),
                "native-remote-task-sheet\n",
            )
        with patch(
            "hala.geometry.crs_foundation._native_crs_execution_chain_format",
            return_value="native-execution-chain\n",
        ):
            self.assertEqual(
                crs_execution_chain_format(chain),
                "native-execution-chain\n",
            )
        with patch(
            "hala.geometry.crs_foundation._native_crs_promotion_readiness_format",
            return_value="native-promotion-readiness\n",
        ):
            self.assertEqual(
                crs_promotion_readiness_format(readiness),
                "native-promotion-readiness\n",
            )
        with patch(
            "hala.geometry.crs_foundation._native_crs_workflow_asset_bundle_format",
            return_value="native-workflow-asset-bundle\n",
        ):
            self.assertEqual(
                crs_workflow_asset_bundle_format(bundle),
                "native-workflow-asset-bundle\n",
            )

    def test_bridge_and_promotion_plan_records_freeze_stage_checklist_contract(self) -> None:
        bridge = crs_bridge_plan_record_lookup("bridge_filegdb_boundary_probe")
        promotion = crs_promotion_plan_record_for_capability("seven_parameter_chain")

        self.assertIsNotNone(bridge)
        self.assertIsNotNone(promotion)

        assert bridge is not None
        assert promotion is not None

        self.assertEqual(
            package_crs_bridge_plan_record_lookup("bridge_filegdb_boundary_probe"),
            bridge,
        )
        self.assertEqual(
            package_crs_promotion_plan_record_for_capability("seven_parameter_chain"),
            promotion,
        )
        self.assertEqual(
            crs_bridge_plan_lookup("bridge_filegdb_boundary_probe")["exit_condition"],
            bridge.exit_condition,
        )
        self.assertEqual(
            promotion,
            crs_promotion_plan_record_lookup("promote_seven_parameter_chain"),
        )

        self.assertEqual(bridge.allowed_stage, CrsFoundationStage.FOUNDATION_FROZEN)
        self.assertEqual(
            bridge.validation_reference,
            "import_boundary_samples/filegdb_precision_boundary",
        )
        self.assertIn("self-developed FileGDB boundary reader", bridge.replacement_plan)

        self.assertEqual(promotion.current_commitment, CrsCommitment.INTERNAL_VALIDATION)
        self.assertEqual(promotion.target_commitment, CrsCommitment.PUBLIC_MAINLINE)
        self.assertEqual(promotion.promotion_stage, CrsFoundationStage.FIRST_USABLE)
        self.assertEqual(
            promotion.required_gate_ids,
            ("survey_horizontal_datum_consistency", "diagnostic_trace_completeness"),
        )
        self.assertIn(
            "stable diagnostics, baseline comparisons",
            promotion.exit_condition,
        )

        bridge_text = crs_bridge_plan_format(bridge)
        promotion_text = crs_promotion_plan_format("promote_seven_parameter_chain")
        self.assertEqual(
            package_crs_bridge_plan_format("bridge_filegdb_boundary_probe"),
            bridge_text,
        )
        self.assertEqual(
            package_crs_promotion_plan_format("promote_seven_parameter_chain"),
            promotion_text,
        )
        self.assertIn("bridge_id=bridge_filegdb_boundary_probe\n", bridge_text)
        self.assertIn("allowed_stage=foundation_frozen\n", bridge_text)
        self.assertIn(
            "replacement_plan=Replace with a self-developed FileGDB boundary reader",
            bridge_text,
        )
        self.assertIn("promotion_id=promote_seven_parameter_chain\n", promotion_text)
        self.assertIn("promotion_stage=first_usable\n", promotion_text)
        self.assertIn(
            "required_gates=survey_horizontal_datum_consistency;diagnostic_trace_completeness\n",
            promotion_text,
        )

    def test_governance_assets_are_promoted_to_formal_crs_assets(self) -> None:
        asset_manifest = crs_asset_manifest()
        asset_names = crs_asset_names()
        foundation_packet_asset = crs_asset("foundation_packet")
        bridge_asset = crs_asset("bridge_plans")
        promotion_asset = crs_asset("promotion_plans")
        packet = crs_foundation_packet_record()
        workspace_entry = crs_workspace_entry_record()

        self.assertIn("bridge_plans", asset_manifest)
        self.assertIn("promotion_plans", asset_manifest)
        self.assertIn("foundation_packet", asset_names)
        self.assertIn("bridge_plans", asset_names)
        self.assertIn("promotion_plans", asset_names)
        self.assertEqual(
            foundation_packet_asset["packet"],
            "P1-GIS-CRS-FOUNDATION-001",
        )
        self.assertEqual(
            bridge_asset["object_type"],
            "hala.gis.crs_bridge_plans",
        )
        self.assertEqual(
            promotion_asset["object_type"],
            "hala.gis.crs_promotion_plans",
        )
        self.assertEqual(
            tuple(item["bridge_id"] for item in bridge_asset["bridge_plans"]),
            tuple(item["bridge_id"] for item in crs_bridge_plans()),
        )
        self.assertEqual(
            tuple(item["promotion_id"] for item in promotion_asset["promotion_plans"]),
            tuple(item["promotion_id"] for item in crs_promotion_plans()),
        )
        self.assertIn("bridge_plans", packet.frozen_asset_ids)
        self.assertIn("promotion_plans", packet.frozen_asset_ids)
        self.assertIn("temporal_reference_contracts", packet.frozen_asset_ids)
        self.assertIn("bridge_plans", workspace_entry.formal_asset_manifest)
        self.assertIn("promotion_plans", workspace_entry.formal_asset_manifest)

    def test_foundation_asset_document_queries_cover_formal_governance_assets(self) -> None:
        asset_manifest = crs_asset_manifest()
        documents = crs_foundation_asset_documents()
        bridge_document = crs_foundation_asset_document("bridge_plans")
        promotion_document = crs_foundation_asset_document(asset_manifest["promotion_plans"])
        foundation_packet_document = crs_foundation_asset_document("foundation_packet")
        workspace_entry_document = crs_foundation_asset_document("workspace_entry")

        self.assertEqual(package_crs_foundation_asset_documents(), documents)
        self.assertEqual(set(documents), set(asset_manifest.values()))
        self.assertEqual(bridge_document, crs_asset("bridge_plans"))
        self.assertEqual(promotion_document, crs_asset("promotion_plans"))
        self.assertEqual(
            package_crs_foundation_asset_document("bridge_plans"),
            bridge_document,
        )
        self.assertEqual(
            package_crs_foundation_asset_document(asset_manifest["promotion_plans"]),
            promotion_document,
        )

        self.assertIsNotNone(foundation_packet_document)
        self.assertIsNotNone(workspace_entry_document)
        assert foundation_packet_document is not None
        assert workspace_entry_document is not None

        self.assertEqual(
            foundation_packet_document["packet"],
            crs_foundation_packet_record().packet,
        )
        self.assertIn("asset_paths", foundation_packet_document)
        self.assertEqual(
            workspace_entry_document["formal_asset_manifest"]["bridge_plans"],
            asset_manifest["bridge_plans"],
        )
        self.assertEqual(
            workspace_entry_document["acceptance_report"]["gate_count"],
            crs_acceptance_report_record().gate_count,
        )

        bridge_text = crs_foundation_asset_document_read("bridge_plans")
        promotion_text = package_crs_foundation_asset_document_read("promotion_plans")
        self.assertIn('"object_type": "hala.gis.crs_bridge_plans"', bridge_text)
        self.assertIn('"promotion_id": "promote_seven_parameter_chain"', promotion_text)
        self.assertIsNone(crs_foundation_asset_document("missing_governance_asset"))
        with self.assertRaises(KeyError):
            crs_foundation_asset_document_read("missing_governance_asset")

        self.assertIn("crs_foundation_asset_document", geometry_package.__all__)
        self.assertIn("crs_foundation_asset_document_read", geometry_package.__all__)
        self.assertIn("crs_foundation_asset_documents", geometry_package.__all__)

    def test_reference_relation_records_freeze_workflow_contract(self) -> None:
        relation_id = "relation_arcgis_repository_workflow"
        relation = crs_reference_relation_record_lookup(relation_id)
        relation_dict = crs_reference_relation_lookup(relation_id)

        self.assertIsNotNone(relation)
        self.assertIsNotNone(relation_dict)

        assert relation is not None
        assert relation_dict is not None

        workflow = crs_workflow_freeze_record_lookup(relation.workflow_id)
        self.assertIsNotNone(workflow)
        assert workflow is not None

        self.assertEqual(
            package_crs_reference_relation_record_lookup(relation_id),
            relation,
        )
        self.assertEqual(relation.workflow_id, str(relation_dict["workflow_id"]))
        self.assertEqual(relation.subject_id, str(relation_dict["subject_id"]))
        self.assertEqual(
            relation.reference_profile,
            str(relation_dict["reference_profile"]),
        )
        self.assertIn(relation.relation_id, workflow.reference_relation_ids)

        text = crs_reference_relation_format(relation)
        self.assertEqual(
            package_crs_reference_relation_format(relation_id),
            text,
        )
        self.assertIn(f"relation_id={relation.relation_id}\n", text)
        self.assertIn(f"workflow_id={relation.workflow_id}\n", text)
        self.assertIn(f"subject_id={relation.subject_id}\n", text)
        self.assertIn(f"reference_profile={relation.reference_profile}\n", text)
        self.assertIn(f"relation_kind={relation.relation_kind}\n", text)

    def test_capability_commitment_split_freezes_public_internal_boundary(self) -> None:
        split = crs_capability_commitment_split()
        geodesic_plan = crs_promotion_plan_for_capability("ellipsoid_geodesic_mainline")
        seven_parameter_plan = crs_promotion_plan_for_capability("seven_parameter_chain")
        grid_correction_plan = crs_promotion_plan_for_capability("grid_correction_chain")
        hardware_plan = crs_promotion_plan_for_capability("hardware_promotion_evaluation")

        self.assertEqual(
            split["public_mainline"],
            (
                "crs_registry_asset",
                "survey_area_template_asset",
                "remote_sensing_task_sheet_asset",
                "dem_layer_cache_asset",
                "projection_pipeline_evaluation",
                "temporal_reference_contracts",
            ),
        )
        self.assertEqual(
            split["internal_validation"],
            (
                "ellipsoid_geodesic_mainline",
                "seven_parameter_chain",
                "grid_correction_chain",
                "hardware_promotion_evaluation",
            ),
        )
        self.assertTrue(set(split["public_mainline"]).isdisjoint(split["internal_validation"]))
        self.assertEqual(
            package_crs_promotion_plan_for_capability("ellipsoid_geodesic_mainline"),
            geodesic_plan,
        )
        self.assertEqual(
            geodesic_plan["promotion_id"] if geodesic_plan else None,
            "promote_ellipsoid_geodesic_mainline",
        )
        self.assertEqual(
            seven_parameter_plan["promotion_id"] if seven_parameter_plan else None,
            "promote_seven_parameter_chain",
        )
        self.assertEqual(
            grid_correction_plan["promotion_id"] if grid_correction_plan else None,
            "promote_grid_correction_chain",
        )
        self.assertEqual(
            hardware_plan["promotion_id"] if hardware_plan else None,
            "promote_hardware_paths",
        )
        self.assertIsNone(crs_promotion_plan_for_capability("projection_pipeline_evaluation"))
        self.assertIsNone(
            crs_promotion_plan_record_for_capability("projection_pipeline_evaluation")
        )
        self.assertIsNone(crs_promotion_readiness_for_capability("projection_pipeline_evaluation"))
        self.assertEqual(
            tuple(
                readiness.promotion_id
                for capability_id in split["internal_validation"]
                for readiness in [crs_promotion_readiness_for_capability(capability_id)]
                if readiness is not None
            ),
            (
                "promote_ellipsoid_geodesic_mainline",
                "promote_seven_parameter_chain",
                "promote_grid_correction_chain",
                "promote_hardware_paths",
            ),
        )

    def test_frozen_contract_tables_expose_structured_python_records(self) -> None:
        capability = crs_capability_record_lookup("projection_pipeline_evaluation")
        capability_dict = crs_capability_lookup("projection_pipeline_evaluation")
        formal_object = crs_formal_object_record_lookup("remote_sensing_task_sheet")
        formal_object_dict = crs_formal_object_lookup("remote_sensing_task_sheet")
        survey_template_formal_object = crs_formal_object_record_lookup("survey_area_template")
        survey_template_formal_object_dict = crs_formal_object_lookup("survey_area_template")
        workflow = crs_workflow_contract_record_lookup(
            "remote_sensing_preprocessing_and_thematic_interpretation"
        )
        workflow_dict = crs_workflow_contract_lookup(
            "remote_sensing_preprocessing_and_thematic_interpretation"
        )
        reuse_point = crs_shared_reuse_point_record_lookup("reuse_runtime_error_model")
        reuse_point_dict = crs_shared_reuse_point_lookup("reuse_runtime_error_model")
        delivery = crs_stage_delivery_record_lookup("delivery_public_samples")
        delivery_dict = crs_stage_delivery_lookup("delivery_public_samples")
        execution_delivery = crs_stage_delivery_record_lookup("delivery_execution_chains")
        execution_delivery_dict = crs_stage_delivery_lookup("delivery_execution_chains")
        public_sample = crs_public_sample_record_lookup("filegdb_precision_boundary")
        public_sample_dict = crs_public_sample_lookup("filegdb_precision_boundary")

        self.assertIsNotNone(capability)
        self.assertIsNotNone(capability_dict)
        self.assertIsNotNone(formal_object)
        self.assertIsNotNone(formal_object_dict)
        self.assertIsNotNone(survey_template_formal_object)
        self.assertIsNotNone(survey_template_formal_object_dict)
        self.assertIsNotNone(workflow)
        self.assertIsNotNone(workflow_dict)
        self.assertIsNotNone(reuse_point)
        self.assertIsNotNone(reuse_point_dict)
        self.assertIsNotNone(delivery)
        self.assertIsNotNone(delivery_dict)
        self.assertIsNotNone(execution_delivery)
        self.assertIsNotNone(execution_delivery_dict)
        self.assertIsNotNone(public_sample)
        self.assertIsNotNone(public_sample_dict)

        assert capability is not None
        assert capability_dict is not None
        assert formal_object is not None
        assert formal_object_dict is not None
        assert survey_template_formal_object is not None
        assert survey_template_formal_object_dict is not None
        assert workflow is not None
        assert workflow_dict is not None
        assert reuse_point is not None
        assert reuse_point_dict is not None
        assert delivery is not None
        assert delivery_dict is not None
        assert execution_delivery is not None
        assert execution_delivery_dict is not None
        assert public_sample is not None
        assert public_sample_dict is not None

        self.assertEqual(
            package_crs_capability_record_lookup("projection_pipeline_evaluation"),
            capability,
        )
        self.assertEqual(
            package_crs_formal_object_record_lookup("remote_sensing_task_sheet"),
            formal_object,
        )
        self.assertEqual(
            package_crs_formal_object_record_lookup("survey_area_template"),
            survey_template_formal_object,
        )
        self.assertEqual(
            package_crs_workflow_contract_record_lookup(
                "remote_sensing_preprocessing_and_thematic_interpretation"
            ),
            workflow,
        )
        self.assertEqual(
            package_crs_shared_reuse_point_record_lookup("reuse_runtime_error_model"),
            reuse_point,
        )
        self.assertEqual(
            package_crs_stage_delivery_record_lookup("delivery_public_samples"),
            delivery,
        )
        self.assertEqual(
            package_crs_stage_delivery_record_lookup("delivery_execution_chains"),
            execution_delivery,
        )
        self.assertEqual(
            package_crs_public_sample_record_lookup("filegdb_precision_boundary"),
            public_sample,
        )

        self.assertEqual(capability.capability_id, str(capability_dict["capability_id"]))
        self.assertEqual(capability.commitment, CrsCommitment.PUBLIC_MAINLINE)
        capability_text = crs_capability_format(capability)
        self.assertEqual(
            package_crs_capability_format("projection_pipeline_evaluation"),
            capability_text,
        )
        self.assertIn("capability_id=projection_pipeline_evaluation\n", capability_text)
        self.assertIn("promotion_stage=foundation_frozen\n", capability_text)

        self.assertEqual(formal_object.object_id, str(formal_object_dict["object_id"]))
        formal_object_text = crs_formal_object_format(formal_object)
        self.assertEqual(
            package_crs_formal_object_format("remote_sensing_task_sheet"),
            formal_object_text,
        )
        self.assertIn("object_type=remote_sensing_task_sheet\n", formal_object_text)
        self.assertIn(
            "required_workflows=remote_sensing_preprocessing_and_thematic_interpretation\n",
            formal_object_text,
        )
        self.assertEqual(
            survey_template_formal_object.object_id,
            str(survey_template_formal_object_dict["object_id"]),
        )
        self.assertEqual(
            survey_template_formal_object.required_by_workflows,
            (
                "coordinate_system_repository_and_survey_area_preparation",
                "vector_raster_import_and_quality_validation",
                "remote_sensing_preprocessing_and_thematic_interpretation",
            ),
        )
        survey_template_formal_object_text = crs_formal_object_format(
            survey_template_formal_object
        )
        self.assertEqual(
            package_crs_formal_object_format("survey_area_template"),
            survey_template_formal_object_text,
        )
        self.assertIn("object_type=survey_area_template\n", survey_template_formal_object_text)
        self.assertIn(
            "required_workflows=coordinate_system_repository_and_survey_area_preparation;"
            "vector_raster_import_and_quality_validation;"
            "remote_sensing_preprocessing_and_thematic_interpretation\n",
            survey_template_formal_object_text,
        )

        self.assertEqual(workflow.workflow_id, str(workflow_dict["workflow_id"]))
        workflow_text = crs_workflow_contract_format(workflow)
        self.assertEqual(
            package_crs_workflow_contract_format(
                "remote_sensing_preprocessing_and_thematic_interpretation"
            ),
            workflow_text,
        )
        self.assertIn(
            "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation\n",
            workflow_text,
        )
        self.assertIn(
            "required_objects=crs_registry;survey_area_template;remote_sensing_task_sheet;dem_layer_cache\n",
            workflow_text,
        )

        self.assertEqual(reuse_point.reuse_id, str(reuse_point_dict["reuse_id"]))
        reuse_text = crs_shared_reuse_point_format(reuse_point)
        self.assertEqual(
            package_crs_shared_reuse_point_format("reuse_runtime_error_model"),
            reuse_text,
        )
        self.assertIn(
            "shared_components=runtime.error_model;runtime.diagnostic_tags\n",
            reuse_text,
        )
        self.assertIn("frozen_stage=foundation_frozen\n", reuse_text)

        self.assertEqual(delivery.delivery_id, str(delivery_dict["delivery_id"]))
        delivery_text = crs_stage_delivery_format(delivery)
        self.assertEqual(
            package_crs_stage_delivery_format("delivery_public_samples"),
            delivery_text,
        )
        self.assertIn("delivery_id=delivery_public_samples\n", delivery_text)
        self.assertIn("category=public_sample\n", delivery_text)

        self.assertEqual(
            execution_delivery.delivery_id,
            str(execution_delivery_dict["delivery_id"]),
        )
        execution_delivery_text = crs_stage_delivery_format(execution_delivery)
        self.assertEqual(
            package_crs_stage_delivery_format("delivery_execution_chains"),
            execution_delivery_text,
        )
        self.assertIn("delivery_id=delivery_execution_chains\n", execution_delivery_text)
        self.assertIn("category=execution_chain\n", execution_delivery_text)
        self.assertIn("asset_id=execution_chains\n", execution_delivery_text)

        self.assertEqual(public_sample.sample_id, str(public_sample_dict["sample_id"]))
        public_sample_text = crs_public_sample_format(public_sample)
        self.assertEqual(
            package_crs_public_sample_format("filegdb_precision_boundary"),
            public_sample_text,
        )
        self.assertIn("sample_id=filegdb_precision_boundary\n", public_sample_text)
        self.assertIn("commitment=public_mainline\n", public_sample_text)

    def test_promotion_readiness_freezes_stage_archive_and_bridge_blockers(self) -> None:
        geodesic = crs_promotion_readiness_lookup("promote_ellipsoid_geodesic_mainline")
        seven_parameter = crs_promotion_readiness_lookup("promote_seven_parameter_chain")
        grid_correction = crs_promotion_readiness_lookup("promote_grid_correction_chain")
        hardware = crs_promotion_readiness_lookup("promote_hardware_paths")

        self.assertIsNotNone(geodesic)
        self.assertIsNotNone(seven_parameter)
        self.assertIsNotNone(grid_correction)
        self.assertIsNotNone(hardware)

        assert geodesic is not None
        assert seven_parameter is not None
        assert grid_correction is not None
        assert hardware is not None

        self.assertEqual(
            crs_promotion_readiness_for_capability("ellipsoid_geodesic_mainline"),
            geodesic,
        )
        self.assertEqual(
            crs_promotion_readiness_for_capability("seven_parameter_chain"),
            seven_parameter,
        )
        self.assertEqual(
            crs_promotion_readiness_for_capability("hardware_promotion_evaluation"),
            hardware,
        )

        self.assertEqual(geodesic.current_commitment, CrsCommitment.INTERNAL_VALIDATION)
        self.assertEqual(geodesic.target_commitment, CrsCommitment.PUBLIC_MAINLINE)
        self.assertEqual(geodesic.promotion_stage, CrsFoundationStage.FIRST_USABLE)
        self.assertFalse(geodesic.stage_requirement_satisfied)
        self.assertEqual(geodesic.blocking_reasons, ("stage_gate",))
        self.assertEqual(geodesic.bridge_dependency_ids, ())
        self.assertTrue(geodesic.all_chains_archive_ready)
        self.assertIn("first_usable", geodesic.next_action)

        self.assertEqual(seven_parameter.blocking_reasons, ("stage_gate", "external_bridges"))
        self.assertEqual(seven_parameter.bridge_dependency_ids, ("bridge_grid_reference_sample",))
        self.assertTrue(seven_parameter.all_chains_compare_ready)
        self.assertTrue(seven_parameter.all_chains_archive_ready)
        self.assertTrue(seven_parameter.all_chains_trace_ready)
        self.assertFalse(seven_parameter.ready_for_promotion)

        self.assertEqual(grid_correction.current_commitment, CrsCommitment.INTERNAL_VALIDATION)
        self.assertEqual(grid_correction.target_commitment, CrsCommitment.PUBLIC_MAINLINE)
        self.assertEqual(grid_correction.promotion_stage, CrsFoundationStage.CROSS_MODULE)
        self.assertEqual(
            grid_correction.blocking_reasons,
            ("stage_gate", "archive_ready", "external_bridges"),
        )
        self.assertEqual(
            grid_correction.bridge_dependency_ids,
            ("bridge_grid_reference_sample", "bridge_filegdb_boundary_probe"),
        )
        self.assertTrue(grid_correction.all_chains_compare_ready)
        self.assertFalse(grid_correction.all_chains_archive_ready)
        self.assertTrue(grid_correction.all_chains_trace_ready)
        self.assertFalse(grid_correction.ready_for_promotion)
        self.assertIn("cross_module", grid_correction.next_action)

        self.assertEqual(hardware.current_commitment, CrsCommitment.INTERNAL_VALIDATION)
        self.assertEqual(hardware.target_commitment, CrsCommitment.PUBLIC_MAINLINE)
        self.assertEqual(hardware.promotion_stage, CrsFoundationStage.PERFORMANCE_CLOSURE)
        self.assertFalse(hardware.stage_requirement_satisfied)
        self.assertEqual(
            hardware.passed_gate_ids,
            ("large_imagery_throughput", "large_imagery_peak_memory"),
        )
        self.assertEqual(hardware.missing_gate_ids, ())
        self.assertEqual(
            hardware.chain_ids,
            ("hardware_promotion_imagery_performance_closure",),
        )
        self.assertEqual(hardware.bridge_dependency_ids, ())
        self.assertEqual(hardware.blocking_reasons, ("stage_gate",))
        self.assertTrue(hardware.all_chains_compare_ready)
        self.assertTrue(hardware.all_chains_archive_ready)
        self.assertTrue(hardware.all_chains_trace_ready)
        self.assertFalse(hardware.ready_for_promotion)
        self.assertIn("performance_closure", hardware.next_action)
        self.assertIsNone(crs_promotion_readiness_for_capability("projection_pipeline_evaluation"))

    def test_promotion_readiness_formatter_freezes_delivery_text_contract(self) -> None:
        readiness = crs_promotion_readiness_lookup("promote_grid_correction_chain")

        self.assertIsNotNone(readiness)
        assert readiness is not None

        readiness_text = crs_promotion_readiness_format(readiness)
        self.assertEqual(
            package_crs_promotion_readiness_format(readiness.promotion_id),
            readiness_text,
        )
        self.assertIn("promotion_id=promote_grid_correction_chain\n", readiness_text)
        self.assertIn("capability_id=grid_correction_chain\n", readiness_text)
        self.assertIn("display_name=Grid Correction Chain\n", readiness_text)
        self.assertIn("promotion_stage=cross_module\n", readiness_text)
        self.assertIn(
            "bridge_dependency_ids=bridge_grid_reference_sample;bridge_filegdb_boundary_probe\n",
            readiness_text,
        )
        self.assertIn("all_chains_compare_ready=1\n", readiness_text)
        self.assertIn("all_chains_archive_ready=0\n", readiness_text)
        self.assertIn("all_chains_trace_ready=1\n", readiness_text)
        self.assertIn("ready_for_promotion=0\n", readiness_text)
        self.assertIn(
            "blocking_reasons=stage_gate;archive_ready;external_bridges\n",
            readiness_text,
        )
        self.assertIn("next_action=Advance the topic to cross_module", readiness_text)

    def test_freeze_summary_and_report_freeze_ready_contract(self) -> None:
        summary = crs_freeze_summary()
        report = crs_freeze_readiness_report()
        summary_text = crs_freeze_summary_format(summary)
        report_text = crs_freeze_readiness_report_format(report)

        self.assertEqual(summary.packet, "P1-GIS-CRS-FOUNDATION-001")
        self.assertEqual(summary.stage, CrsFoundationStage.FOUNDATION_FROZEN)
        self.assertEqual(summary.public_capability_count, 6)
        self.assertEqual(summary.internal_capability_count, 4)
        self.assertEqual(summary.compare_ready_asset_count, 12)
        self.assertEqual(summary.archive_ready_asset_count, 12)
        self.assertEqual(summary.traceable_task_sheet_count, 2)
        self.assertEqual(summary.formal_object_count, 4)
        self.assertEqual(summary.workflow_count, 3)
        self.assertEqual(summary.stage_delivery_count, 10)
        self.assertEqual(summary.public_sample_count, 4)
        self.assertEqual(summary.bridge_plan_count, 3)
        self.assertEqual(summary.promotion_plan_count, 4)
        self.assertTrue(summary.all_acceptance_passed)
        self.assertTrue(summary.all_core_formats_covered)

        self.assertEqual(report.packet, summary.packet)
        self.assertEqual(report.stage, summary.stage)
        self.assertEqual(report.status, "ready")
        self.assertEqual(report.compare_ready_asset_count, summary.compare_ready_asset_count)
        self.assertEqual(report.archive_ready_asset_count, summary.archive_ready_asset_count)
        self.assertEqual(report.traceable_task_sheet_count, summary.traceable_task_sheet_count)
        self.assertEqual(report.workflow_bundle_count, 3)
        self.assertEqual(
            report.covered_core_formats,
            ("GeoJSON", "GeoPackage", "GeoTIFF", "COG", "Shapefile", "FileGDB"),
        )
        self.assertEqual(report.missing_core_formats, ())
        self.assertEqual(report.missing_required_objects, ())
        self.assertTrue(report.all_acceptance_passed)
        self.assertTrue(report.all_core_formats_covered)
        self.assertTrue(report.all_view_modes_covered)
        self.assertEqual(report.blocking_reasons, ())
        self.assertEqual(
            package_crs_freeze_summary_format(summary.packet),
            summary_text,
        )
        self.assertEqual(
            package_crs_freeze_readiness_report_format(report.packet),
            report_text,
        )
        self.assertEqual(
            summary_text,
            "".join(
                (
                    "packet_id=P1-GIS-CRS-FOUNDATION-001\n",
                    "stage=foundation_frozen\n",
                    "public_capability_count=6\n",
                    "internal_capability_count=4\n",
                    "compare_ready_asset_count=12\n",
                    "archive_ready_asset_count=12\n",
                    "traceable_task_sheet_count=2\n",
                    "formal_object_count=4\n",
                    "workflow_count=3\n",
                    "stage_delivery_count=10\n",
                    "public_sample_count=4\n",
                    "bridge_plan_count=3\n",
                    "promotion_plan_count=4\n",
                    "all_acceptance_passed=1\n",
                    "all_core_formats_covered=1\n",
                )
            ),
        )
        self.assertEqual(
            report_text,
            "".join(
                (
                    "packet_id=P1-GIS-CRS-FOUNDATION-001\n",
                    "stage=foundation_frozen\n",
                    "status=ready\n",
                    "public_capability_count=6\n",
                    "internal_capability_count=4\n",
                    "formal_object_count=4\n",
                    "workflow_count=3\n",
                    "stage_delivery_count=10\n",
                    "public_sample_count=4\n",
                    "bridge_plan_count=3\n",
                    "promotion_plan_count=4\n",
                    "compare_ready_asset_count=12\n",
                    "archive_ready_asset_count=12\n",
                    "traceable_task_sheet_count=2\n",
                    "workflow_bundle_count=3\n",
                    "covered_core_formats=GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB\n",
                    "missing_core_formats=\n",
                    "missing_required_objects=\n",
                    "all_acceptance_passed=1\n",
                    "all_core_formats_covered=1\n",
                    "all_view_modes_covered=1\n",
                    "blocking_reasons=\n",
                )
            ),
        )

    def test_foundation_packet_acceptance_and_workspace_coverage_formatters_freeze_text_contract(
        self,
    ) -> None:
        packet = crs_foundation_packet_record()
        gate = crs_acceptance_gate_lookup("survey_horizontal_datum_consistency")
        report = crs_acceptance_report_record()
        coverage = crs_workspace_coverage()

        self.assertIsNotNone(gate)
        assert gate is not None

        packet_text = crs_foundation_packet_format(packet)
        self.assertEqual(
            package_crs_foundation_packet_format(packet.packet),
            packet_text,
        )
        self.assertIn("packet=P1-GIS-CRS-FOUNDATION-001\n", packet_text)
        self.assertIn("stage=foundation_frozen\n", packet_text)
        self.assertIn(
            "workspace_entry_id=workspace_entry.geometry.coordinate_reference_system\n",
            packet_text,
        )
        self.assertIn(
            "bridge_plan_ids=bridge_epsg_seed_reference;bridge_filegdb_boundary_probe;"
            "bridge_grid_reference_sample\n",
            packet_text,
        )

        gate_text = crs_acceptance_gate_format(gate)
        self.assertEqual(
            package_crs_acceptance_gate_format(gate.gate_id),
            gate_text,
        )
        self.assertIn("gate_id=survey_horizontal_datum_consistency\n", gate_text)
        self.assertIn("threshold=0.020000\n", gate_text)
        self.assertIn("observed_value=0.018000\n", gate_text)
        self.assertIn("passed=1\n", gate_text)
        self.assertIn(
            "diagnostic_tag=crs.acceptance.survey_horizontal\n",
            gate_text,
        )

        report_text = crs_acceptance_report_format(report)
        self.assertEqual(
            package_crs_acceptance_report_format(),
            report_text,
        )
        self.assertIn("gate_count=7\n", report_text)
        self.assertIn("passed_gate_count=7\n", report_text)
        self.assertIn("failed_gate_count=0\n", report_text)
        self.assertIn("pass_ratio=1.000\n", report_text)
        self.assertIn(
            "passed_gate_ids=survey_horizontal_datum_consistency;"
            "survey_vertical_datum_consistency;vector_raster_overlay_correctness;"
            "large_imagery_throughput;large_imagery_peak_memory;"
            "diagnostic_trace_completeness;temporal_reference_trace_completeness\n",
            report_text,
        )
        self.assertIn("failed_gate_ids=\n", report_text)

        coverage_text = crs_workspace_coverage_format(coverage)
        self.assertEqual(
            package_crs_workspace_coverage_format(coverage.entry_id),
            coverage_text,
        )
        self.assertIn(
            "entry_id=workspace_entry.geometry.coordinate_reference_system\n",
            coverage_text,
        )
        self.assertIn("workspace_asset_count=12\n", coverage_text)
        self.assertIn("compare_ready_asset_count=12\n", coverage_text)
        self.assertIn("archive_ready_asset_count=12\n", coverage_text)
        self.assertIn("trace_ready_asset_count=12\n", coverage_text)
        self.assertIn(
            "trace_ready_assets=crs_registry::EPSG:4490;"
            "crs_registry::HALA:CGCS2000_GK_CM114E;crs_registry::EPSG:4326;"
            "crs_registry::EPSG:3857;survey_area_template::national_land_survey_topographic_mapping;"
            "survey_area_template::urban_road_network_navigation;"
            "survey_area_template::remote_sensing_interpretation_block;"
            "remote_sensing_task_sheet::rs_orthorectify_national_survey_block;"
            "remote_sensing_task_sheet::rs_urban_road_network_update;"
            "dem_layer_cache::dem_cache_national_survey;"
            "dem_layer_cache::dem_cache_urban_navigation;"
            "dem_layer_cache::dem_cache_remote_sensing\n",
            coverage_text,
        )
        self.assertIn("all_workspace_assets_compare_ready=1\n", coverage_text)
        self.assertIn("all_workspace_assets_archive_ready=1\n", coverage_text)
        self.assertIn("all_task_sheets_trace_ready=1\n", coverage_text)

    def test_route_and_trace_formatters_freeze_native_text_contract(self) -> None:
        route = crs_format_route_lookup("survey_area_template:urban_road_network_navigation")
        report = crs_task_trace_report("rs_urban_road_network_update")

        self.assertIsNotNone(route)
        self.assertIsNotNone(report)

        assert route is not None
        assert report is not None

        route_text = crs_format_route_format(route)
        self.assertEqual(
            package_crs_format_route_format(route.route_id),
            route_text,
        )
        self.assertIn("route_id=survey_area_template:urban_road_network_navigation\n", route_text)
        self.assertIn("route_kind=survey_area_template\n", route_text)
        self.assertIn(
            "boundary_version=Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe\n",
            route_text,
        )
        self.assertIn(
            "input_formats=GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB\n",
            route_text,
        )

        report_text = crs_task_trace_report_format(report)
        self.assertEqual(
            package_crs_task_trace_report_format(report.task_sheet_id),
            report_text,
        )
        self.assertIn("task_sheet_id=rs_urban_road_network_update\n", report_text)
        self.assertIn("target_template_id=urban_road_network_navigation\n", report_text)
        self.assertIn("source_temporal_frame_id=WGS84_ensemble_dynamic\n", report_text)
        self.assertIn("target_temporal_frame_id=CGCS2000_epoch_2000.0\n", report_text)
        self.assertIn("temporal_reference_aligned=1\n", report_text)
        self.assertIn("traceable=1\n", report_text)

    def test_execution_chain_formatter_freezes_capability_delivery_view_contract(self) -> None:
        chain = crs_execution_chain_record_lookup("seven_parameter_urban_navigation_alignment")

        self.assertIsNotNone(chain)
        assert chain is not None

        chain_text = crs_execution_chain_format(chain)
        self.assertEqual(
            package_crs_execution_chain_format(chain.chain_id),
            chain_text,
        )
        self.assertIn("chain_id=seven_parameter_urban_navigation_alignment\n", chain_text)
        self.assertIn("capability_id=seven_parameter_chain\n", chain_text)
        self.assertIn("bridge_dependencies=bridge_grid_reference_sample\n", chain_text)
        self.assertIn("promotion_stage=first_usable\n", chain_text)
        self.assertIn("public_mainline_ready=0\n", chain_text)

    def test_execution_chain_record_for_route_resolves_frozen_promotion_path(self) -> None:
        geodesic = crs_execution_chain_record_for_route(
            "EPSG:4490",
            "HALA:CGCS2000_GK_CM114E",
            "coordinate_system_repository_and_survey_area_preparation",
        )
        seven_parameter = crs_execution_chain_record_for_route(
            "EPSG:4326",
            "EPSG:4490",
            "remote_sensing_preprocessing_and_thematic_interpretation",
        )
        grid = crs_execution_chain_record_for_route(
            "EPSG:4326",
            "HALA:CGCS2000_GK_CM114E",
            "vector_raster_import_and_quality_validation",
        )
        missing = crs_execution_chain_record_for_route(
            "EPSG:4490",
            "EPSG:4326",
            "remote_sensing_preprocessing_and_thematic_interpretation",
        )

        self.assertEqual(
            geodesic,
            crs_execution_chain_record_lookup("ellipsoid_geodesic_cgcs2000_mainline"),
        )
        self.assertEqual(
            seven_parameter,
            crs_execution_chain_record_lookup("seven_parameter_urban_navigation_alignment"),
        )
        self.assertEqual(
            grid,
            crs_execution_chain_record_lookup("grid_correction_internal_validation_probe"),
        )
        self.assertEqual(
            geometry_package.crs_execution_chain_record_for_route(
                "EPSG:4326",
                "EPSG:4490",
                "remote_sensing_preprocessing_and_thematic_interpretation",
            ),
            seven_parameter,
        )
        self.assertIsNone(missing)
        self.assertIsNone(crs_execution_chain_record_for_route("", "EPSG:4490", "workflow"))
        self.assertIn("crs_execution_chain_record_for_route", geometry_package.__all__)

    def test_remote_sensing_task_sheet_formatter_freezes_viewable_traceable_contract(self) -> None:
        task_sheet = crs_remote_sensing_task_sheet_record_lookup("rs_urban_road_network_update")

        self.assertIsNotNone(task_sheet)
        assert task_sheet is not None

        task_sheet_text = crs_remote_sensing_task_sheet_format(task_sheet)

        self.assertEqual(
            package_crs_remote_sensing_task_sheet_format("rs_urban_road_network_update"),
            task_sheet_text,
        )
        expected_text = "".join(
            (
                f"task_sheet_id={task_sheet.task_sheet_id}\n",
                f"name={task_sheet.display_name}\n",
                f"scenario={task_sheet.scenario}\n",
                f"workflow={task_sheet.workflow_id}\n",
                f"source_crs={task_sheet.source_crs_id}\n",
                f"target_crs={task_sheet.target_crs_id}\n",
                f"source_formats={';'.join(task_sheet.source_formats)}\n",
                f"target_products={';'.join(task_sheet.target_products)}\n",
                f"dem_cache={task_sheet.dem_cache_id}\n",
                f"target_gsd_m={task_sheet.target_gsd_m:.3f}\n",
                f"asset_path={task_sheet.asset_path}\n",
                f"commitment={task_sheet.commitment.value}\n",
                "schema_version=1\n",
                "metadata:\n",
                *(f"  {field.key}={field.value}\n" for field in task_sheet.metadata_fields),
                "diagnostics:\n",
                *(
                    f"  {diagnostic.code}|{diagnostic.severity}|{diagnostic.diagnostic_tag}\n"
                    for diagnostic in task_sheet.diagnostics
                ),
                "version_traces:\n",
                *(
                    f"  {version.version_tag}|{version.recorded_at}|{version.evidence_asset}\n"
                    for version in task_sheet.version_traces
                ),
            )
        )
        self.assertEqual(task_sheet_text, expected_text)

    def test_registry_compare_freezes_formal_diff_contract(self) -> None:
        diff = crs_registry_compare("EPSG:4490", "HALA:CGCS2000_GK_CM114E")

        self.assertTrue(diff.same_datum)
        self.assertTrue(diff.same_temporal_frame)
        self.assertFalse(diff.same_coordinate_kind)
        self.assertFalse(diff.same_unit)
        self.assertTrue(diff.same_axis_count)
        self.assertAlmostEqual(diff.accuracy_gap_m, 0.01, places=6)
        self.assertAlmostEqual(diff.epoch_gap_years, 0.0, places=6)
        self.assertAlmostEqual(diff.compatibility_score, 69.95, places=6)
        self.assertEqual(diff.compare_basis, "china_surveying")

        text = crs_registry_diff_format(diff)
        self.assertEqual(
            package_crs_registry_diff_format("EPSG:4490", "HALA:CGCS2000_GK_CM114E"),
            text,
        )
        self.assertIn("left_crs=EPSG:4490\n", text)
        self.assertIn("right_crs=HALA:CGCS2000_GK_CM114E\n", text)
        self.assertIn("same_unit=0\n", text)
        self.assertIn("compatibility_score=69.950\n", text)
        self.assertIn("compare_basis=china_surveying\n", text)

    def test_native_registry_diff_prefers_native_compare_basis_and_keeps_asset_fallback(self) -> None:
        native = crs_module._NativeCrsRegistryDiff(
            left_crs_id=b"EPSG:4490",
            right_crs_id=b"EPSG:4326",
            same_datum=0,
            same_temporal_frame=0,
            same_coordinate_kind=1,
            same_unit=1,
            same_axis_count=1,
            accuracy_gap_m=1.98,
            epoch_gap_years=16.0,
            compatibility_score=27.1,
            compare_basis=b"cross_group_baseline",
        )

        from_native = crs_module._registry_diff_from_native(native)
        self.assertEqual(from_native.compare_basis, "cross_group_baseline")

        native.compare_basis = None
        with patch(
            "hala.geometry.crs_foundation.crs_registry_compare_pair_lookup",
            return_value={"compare_basis": "asset_fallback_basis"},
        ):
            from_fallback = crs_module._registry_diff_from_native(native)

        self.assertEqual(from_fallback.compare_basis, "asset_fallback_basis")

    def test_registry_entry_and_survey_template_formatters_freeze_direct_asset_view(self) -> None:
        registry_entry = crs_registry_entry_record_lookup("EPSG:4490")
        survey_template = crs_survey_area_template_record_lookup("urban_road_network_navigation")

        self.assertIsNotNone(registry_entry)
        self.assertIsNotNone(survey_template)

        assert registry_entry is not None
        assert survey_template is not None

        registry_text = crs_registry_entry_format(registry_entry)
        self.assertEqual(
            package_crs_registry_entry_format(registry_entry.crs_id),
            registry_text,
        )
        self.assertIn("crs_id=EPSG:4490\n", registry_text)
        self.assertIn("name=CGCS2000 Geographic 2D\n", registry_text)
        self.assertIn("comparison_group=china_surveying\n", registry_text)
        self.assertIn("schema_version=1\n", registry_text)
        self.assertIn("supports_grid_correction_chain=0\n", registry_text)
        self.assertIn("supports_projection_pipeline_eval=1\n", registry_text)
        self.assertIn("crs_registry_entry_format", geometry_package.__all__)

        template_text = crs_survey_area_template_format("urban_road_network_navigation")
        self.assertEqual(
            package_crs_survey_area_template_format(survey_template.template_id),
            template_text,
        )
        self.assertIn("template_id=urban_road_network_navigation\n", template_text)
        self.assertIn("workflow=vector_raster_import_and_quality_validation\n", template_text)
        self.assertIn("dem_cache=dem_cache_urban_navigation\n", template_text)
        self.assertIn("schema_version=1\n", template_text)
        self.assertIn(
            "boundary_version=Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe\n",
            template_text,
        )
        self.assertIn(
            "output_formats=GeoPackage;GeoJSON;COG;routing_workspace_archive\n",
            template_text,
        )
        self.assertIn("crs_survey_area_template_format", geometry_package.__all__)

    def test_archive_record_formatter_freezes_compare_ready_archive_contract(self) -> None:
        record = crs_archive_record_lookup(
            "remote_sensing_task_sheet",
            "rs_urban_road_network_update",
        )

        self.assertIsNotNone(record)

        assert record is not None

        text = crs_archive_record_format(record)
        self.assertEqual(
            package_crs_archive_record_format(
                "remote_sensing_task_sheet",
                "rs_urban_road_network_update",
            ),
            text,
        )
        self.assertEqual(record.compare_anchor, "EPSG:4490")
        self.assertIn(
            "object_key=remote_sensing_task_sheet::rs_urban_road_network_update\n",
            text,
        )
        self.assertIn("object_type=remote_sensing_task_sheet\n", text)
        self.assertIn("version_tag=hala.gis.crs.foundation.v1.3\n", text)
        self.assertIn(
            "workflow_ids=remote_sensing_preprocessing_and_thematic_interpretation\n",
            text,
        )
        self.assertIn("compare_anchor=EPSG:4490\n", text)
        self.assertIn(
            "archive_scope=Remote sensing preprocessing and thematic interpretation\n",
            text,
        )
        self.assertIn(
            "trace_anchor=remote_sensing_assets/task_sheets/rs_urban_road_network_update\n",
            text,
        )

    def test_asset_snapshot_lookup_freezes_versioned_formal_payload_contract(self) -> None:
        snapshot = crs_asset_snapshot_record_lookup(
            "dem_layer_cache",
            "dem_cache_remote_sensing",
        )

        self.assertIsNotNone(snapshot)
        assert snapshot is not None

        self.assertEqual(
            package_crs_asset_snapshot_record_lookup(
                "dem_layer_cache",
                "dem_cache_remote_sensing",
            ),
            snapshot,
        )
        self.assertEqual(snapshot.object_type.value, "dem_layer_cache")
        self.assertEqual(snapshot.object_id, "dem_cache_remote_sensing")
        self.assertEqual(snapshot.asset_path, "terrain_assets/dem_layer_cache/remote_sensing")
        self.assertEqual(snapshot.schema_version, 1)
        self.assertEqual(snapshot.version_tag, "hala.gis.crs.foundation.v1")
        self.assertEqual(snapshot.payload.cache_id, "dem_cache_remote_sensing")
        self.assertEqual(len(snapshot.payload.levels), 4)

        text = crs_asset_snapshot_format(snapshot)
        self.assertEqual(
            package_crs_asset_snapshot_format(
                "dem_layer_cache",
                "dem_cache_remote_sensing",
            ),
            text,
        )
        self.assertIn(
            "snapshot_object_key=dem_layer_cache::dem_cache_remote_sensing\n",
            text,
        )
        self.assertIn("snapshot_schema_version=1\n", text)
        self.assertIn("snapshot_version_tag=hala.gis.crs.foundation.v1\n", text)
        self.assertIn("cache_id=dem_cache_remote_sensing\n", text)
        self.assertIn("level_count=4\n", text)

    def test_asset_snapshot_formats_registry_payload_for_workspace_view(self) -> None:
        text = crs_asset_snapshot_format("crs_registry", "EPSG:4490")

        self.assertEqual(
            package_crs_asset_snapshot_format("crs_registry", "EPSG:4490"),
            text,
        )
        self.assertIn("snapshot_object_type=crs_registry\n", text)
        self.assertIn("snapshot_object_id=EPSG:4490\n", text)
        self.assertIn("crs_id=EPSG:4490\n", text)
        self.assertIn("comparison_group=china_surveying\n", text)
        self.assertIn("supports_geodesic_mainline=1\n", text)

    def test_remote_task_sheet_snapshot_uses_latest_version_trace_for_replay_contract(self) -> None:
        snapshot = crs_asset_snapshot_record_lookup(
            "remote_sensing_task_sheet",
            "rs_urban_road_network_update",
        )

        self.assertIsNotNone(snapshot)
        assert snapshot is not None

        self.assertEqual(snapshot.version_tag, "hala.gis.crs.foundation.v1.3")
        self.assertEqual(snapshot.payload.task_sheet_id, "rs_urban_road_network_update")

        text = crs_asset_snapshot_format(snapshot)
        self.assertEqual(
            package_crs_asset_snapshot_format(
                "remote_sensing_task_sheet",
                "rs_urban_road_network_update",
            ),
            text,
        )
        self.assertIn("snapshot_object_type=remote_sensing_task_sheet\n", text)
        self.assertIn("snapshot_version_tag=hala.gis.crs.foundation.v1.3\n", text)
        self.assertIn("task_sheet_id=rs_urban_road_network_update\n", text)
        self.assertIn("  hala.gis.crs.foundation.v1.3|2026-03-23|", text)

    def test_workflow_asset_bundle_formatter_freezes_public_asset_delivery_contract(self) -> None:
        bundle = crs_workflow_asset_bundle("remote_sensing_preprocessing_and_thematic_interpretation")

        self.assertIsNotNone(bundle)
        assert bundle is not None

        workflow_text = crs_workflow_asset_bundle_format(bundle)
        self.assertEqual(
            package_crs_workflow_asset_bundle_format(bundle.workflow_id),
            workflow_text,
        )
        self.assertIn(
            "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation\n",
            workflow_text,
        )
        self.assertIn(
            "asset_ids=EPSG:4490;HALA:CGCS2000_GK_CM114E;EPSG:4326;EPSG:3857;"
            "remote_sensing_interpretation_block;rs_orthorectify_national_survey_block;"
            "rs_urban_road_network_update;dem_cache_remote_sensing\n",
            workflow_text,
        )
        self.assertIn(
            "integration_targets=desktop_shell.workspace;task_scheduler;project_space\n",
            workflow_text,
        )
        self.assertIn("missing_required_objects=\n", workflow_text)
        self.assertIn("public_mainline_ready=1\n", workflow_text)

    def test_workspace_assets_for_workflow_prefers_native_query_surface(self) -> None:
        workflow_id = "remote_sensing_preprocessing_and_thematic_interpretation"

        def fake_count(encoded_workflow_id: bytes, count_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            count_ptr._obj.value = 2
            return 0

        def fake_get(encoded_workflow_id: bytes, index: int, result_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            result = result_ptr._obj
            if index == 0:
                result.object_type = crs_module._native_object_type_code("crs_registry")
                result.object_id = b"EPSG:4490"
                result.display_name = b"CGCS2000 Geodetic CRS"
                result.asset_path = b"src/hala/geometry/assets/crs_registry_catalog.json"
                result.commitment = crs_module._native_commitment_code(
                    CrsCommitment.PUBLIC_MAINLINE
                )
                result.reuse_workflows = workflow_id.encode("utf-8")
                result.integration_targets = b"desktop_shell.workspace;task_scheduler"
                result.compare_anchor = b"china_surveying"
                result.archive_scope = b"foundation_packet"
                result.trace_anchor = b"geodetic_identity;ellipsoid_forward_inverse"
                return 0
            if index == 1:
                result.object_type = crs_module._native_object_type_code(
                    "remote_sensing_task_sheet"
                )
                result.object_id = b"rs_urban_road_network_update"
                result.display_name = b"Urban Road Network Update Task Sheet"
                result.asset_path = (
                    b"src/hala/geometry/assets/crs_remote_sensing_task_sheets.json"
                )
                result.commitment = crs_module._native_commitment_code(
                    CrsCommitment.PUBLIC_MAINLINE
                )
                result.reuse_workflows = workflow_id.encode("utf-8")
                result.integration_targets = b"desktop_shell.workspace;project_space"
                result.compare_anchor = b"EPSG:4490"
                result.archive_scope = b"foundation_packet"
                result.trace_anchor = b"remote_sensing_interpretation_block"
                return 0
            return 1

        fake_lib = SimpleNamespace(
            hala_gis_crs_workflow_asset_count=fake_count,
            hala_gis_crs_workflow_asset_get=fake_get,
        )

        crs_module._native_workspace_assets_for_workflow.cache_clear()
        try:
            with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
                assets = crs_workspace_assets_for_workflow(workflow_id)
                self.assertEqual(geometry_package.crs_workspace_assets_for_workflow(workflow_id), assets)
        finally:
            crs_module._native_workspace_assets_for_workflow.cache_clear()

        self.assertEqual(
            tuple((asset.object_type.value, asset.object_id) for asset in assets),
            (
                ("crs_registry", "EPSG:4490"),
                ("remote_sensing_task_sheet", "rs_urban_road_network_update"),
            ),
        )
        self.assertTrue(all(workflow_id in asset.reuse_workflows for asset in assets))
        self.assertEqual(len(assets), 2)

    def test_format_routes_for_workflow_prefers_native_query_surface(self) -> None:
        workflow_id = "vector_raster_import_and_quality_validation"

        def fake_count(encoded_workflow_id: bytes, count_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            count_ptr._obj.value = 2
            return 0

        def fake_get(encoded_workflow_id: bytes, index: int, result_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            result = result_ptr._obj
            if index == 0:
                result.route_id = b"survey_area_template:national_land_survey_topographic_mapping"
                result.route_kind = b"survey_area_template"
                result.owner_id = b"national_land_survey_topographic_mapping"
                result.display_name = b"National Land Survey Topographic Mapping"
                result.workflow_id = workflow_id.encode("utf-8")
                result.input_formats = b"GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB"
                result.output_formats = b"GeoJSON;GeoPackage;GeoTIFF;COG"
                result.boundary_version_declaration = b"Shapefile=ESRI_Shape_3.x"
                result.boundary_unit_declaration = b"meter"
                result.boundary_encoding_declaration = b"UTF-8"
                result.boundary_precision_declaration = b"0.001m"
                result.integration_targets = b"desktop_shell.workspace;project_space"
                result.compare_anchor = b"EPSG:4490"
                result.baseline_reference = b""
                return 0
            if index == 1:
                result.route_id = b"survey_area_template:remote_sensing_interpretation_block"
                result.route_kind = b"survey_area_template"
                result.owner_id = b"remote_sensing_interpretation_block"
                result.display_name = b"Remote Sensing Interpretation Block"
                result.workflow_id = workflow_id.encode("utf-8")
                result.input_formats = b"GeoJSON;GeoPackage;GeoTIFF;COG"
                result.output_formats = b"GeoJSON;GeoPackage;COG"
                result.boundary_version_declaration = b"GeoPackage=1.3"
                result.boundary_unit_declaration = b"meter"
                result.boundary_encoding_declaration = b"UTF-8"
                result.boundary_precision_declaration = b"0.010m"
                result.integration_targets = b"desktop_shell.workspace;task_scheduler"
                result.compare_anchor = b"EPSG:4490"
                result.baseline_reference = b"acceptance_samples/vector_raster_overlay_pack"
                return 0
            return 1

        fake_lib = SimpleNamespace(
            hala_gis_crs_format_route_count_for_workflow=fake_count,
            hala_gis_crs_format_route_get_for_workflow=fake_get,
        )

        crs_module._native_format_routes_for_workflow.cache_clear()
        try:
            with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
                routes = crs_format_routes_for_workflow(workflow_id)
                self.assertEqual(geometry_package.crs_format_routes_for_workflow(workflow_id), routes)
        finally:
            crs_module._native_format_routes_for_workflow.cache_clear()

        self.assertEqual(
            tuple(route.route_id for route in routes),
            (
                "survey_area_template:national_land_survey_topographic_mapping",
                "survey_area_template:remote_sensing_interpretation_block",
            ),
        )
        self.assertTrue(all(route.workflow_id == workflow_id for route in routes))
        self.assertEqual(len(routes), 2)

    def test_task_trace_reports_for_workflow_prefers_native_query_surface(self) -> None:
        workflow_id = "remote_sensing_preprocessing_and_thematic_interpretation"

        def fake_count(encoded_workflow_id: bytes, count_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            count_ptr._obj.value = 1
            return 0

        def fake_get(encoded_workflow_id: bytes, index: int, result_ptr: object) -> int:
            self.assertEqual(encoded_workflow_id, workflow_id.encode("utf-8"))
            self.assertEqual(index, 0)
            result = result_ptr._obj
            result.task_sheet_id = b"rs_urban_road_network_update"
            result.display_name = b"Urban Road Network Update Task Sheet"
            result.workflow_id = workflow_id.encode("utf-8")
            result.scenario = b"Remote sensing preprocessing and thematic interpretation"
            result.source_crs_id = b"EPSG:4326"
            result.target_crs_id = b"EPSG:4490"
            result.source_temporal_frame_id = b"WGS84_ensemble_dynamic"
            result.target_temporal_frame_id = b"CGCS2000_epoch_2000.0"
            result.target_template_id = b"urban_road_network_navigation"
            result.dem_cache_id = b"dem_cache_remote_sensing"
            result.metadata_field_count = 14
            result.diagnostic_count = 3
            result.version_trace_count = 3
            result.diagnostic_tags = b"crs.chain.trace;crs.temporal.reference_lock"
            result.version_tags = b"hala.gis.crs.foundation.v1.1;hala.gis.crs.foundation.v1.3"
            result.baseline_reference = b"acceptance_samples/urban_navigation_change_pack"
            result.latest_version_tag = b"hala.gis.crs.foundation.v1.3"
            result.latest_evidence_asset = b"remote_sensing_assets/task_sheets/rs_urban_road_network_update"
            result.latest_recorded_at = b"2026-03-23"
            result.declared_input_format = b"COG"
            result.source_reference_epoch = b"2026.205"
            result.target_reference_epoch = b"2000.000"
            result.temporal_reference_policy = b"source_observation_epoch_to_target_reference_epoch"
            result.format_version_declaration = b"COG=1.0"
            result.unit_declaration = b"meter"
            result.encoding_declaration = b"UTF-8"
            result.precision_declaration = b"0.010m"
            result.compare_anchor = b"EPSG:4490"
            result.archive_scope = b"Remote sensing preprocessing and thematic interpretation"
            result.trace_anchor = b"remote_sensing_assets/task_sheets/rs_urban_road_network_update"
            result.integration_targets = b"desktop_shell.workspace;task_scheduler;project_space"
            result.temporal_reference_aligned = 1
            result.traceable = 1
            return 0

        fake_lib = SimpleNamespace(
            hala_gis_crs_task_trace_report_count_for_workflow=fake_count,
            hala_gis_crs_task_trace_report_get_for_workflow=fake_get,
        )

        crs_module._native_task_trace_reports_for_workflow.cache_clear()
        try:
            with patch("hala.geometry.crs_foundation._load_native_crs_lib", return_value=fake_lib):
                reports = crs_task_trace_reports_for_workflow(workflow_id)
                self.assertEqual(
                    geometry_package.crs_task_trace_reports_for_workflow(workflow_id),
                    reports,
                )
        finally:
            crs_module._native_task_trace_reports_for_workflow.cache_clear()

        self.assertEqual(tuple(report.task_sheet_id for report in reports), ("rs_urban_road_network_update",))
        self.assertTrue(reports[0].traceable)
        self.assertTrue(reports[0].temporal_reference_aligned)
        self.assertEqual(reports[0].workflow_id, workflow_id)

    def test_workflow_route_trace_and_chain_views_align_with_freeze_records(self) -> None:
        validation_workflow_id = "vector_raster_import_and_quality_validation"
        remote_workflow_id = "remote_sensing_preprocessing_and_thematic_interpretation"
        validation = crs_workflow_freeze_record_lookup(validation_workflow_id)
        remote = crs_workflow_freeze_record_lookup(remote_workflow_id)

        self.assertIsNotNone(validation)
        self.assertIsNotNone(remote)

        assert validation is not None
        assert remote is not None

        validation_routes = crs_format_routes_for_workflow(validation_workflow_id)
        remote_reports = crs_task_trace_reports_for_workflow(remote_workflow_id)
        validation_reports = crs_task_trace_reports_for_workflow(validation_workflow_id)
        remote_chains = crs_execution_chain_records_for_workflow(remote_workflow_id)
        validation_chains = crs_execution_chain_records_for_workflow(validation_workflow_id)

        self.assertEqual(
            package_crs_format_routes_for_workflow(validation_workflow_id),
            validation_routes,
        )
        self.assertEqual(
            package_crs_task_trace_reports_for_workflow(remote_workflow_id),
            remote_reports,
        )
        self.assertEqual(
            package_crs_execution_chain_records_for_workflow(remote_workflow_id),
            remote_chains,
        )

        self.assertEqual(
            tuple(route.route_id for route in validation_routes),
            validation.format_route_ids,
        )
        self.assertEqual(
            tuple(report.task_sheet_id for report in remote_reports),
            remote.task_trace_report_ids,
        )
        self.assertEqual(validation_reports, ())
        self.assertEqual(
            tuple(chain.chain_id for chain in remote_chains),
            remote.public_execution_chain_ids + remote.internal_validation_chain_ids,
        )
        self.assertEqual(
            tuple(chain.chain_id for chain in validation_chains),
            validation.internal_validation_chain_ids,
        )
        self.assertEqual(crs_format_routes_for_workflow(""), ())
        self.assertEqual(crs_task_trace_reports_for_workflow(""), ())
        self.assertEqual(crs_execution_chain_records_for_workflow(""), ())
        self.assertIn("crs_format_routes_for_workflow", geometry_package.__all__)
        self.assertIn("crs_task_trace_reports_for_workflow", geometry_package.__all__)
        self.assertIn("crs_execution_chain_records_for_workflow", geometry_package.__all__)

    def test_workflow_freeze_records_expose_stage_relationships(self) -> None:
        records = crs_workflow_freeze_records()
        survey = crs_workflow_freeze_record_lookup(
            "coordinate_system_repository_and_survey_area_preparation"
        )
        validation = crs_workflow_freeze_record_lookup(
            "vector_raster_import_and_quality_validation"
        )
        remote = crs_workflow_freeze_record_lookup(
            "remote_sensing_preprocessing_and_thematic_interpretation"
        )

        self.assertEqual(len(records), 3)
        self.assertEqual(
            package_crs_workflow_freeze_record_lookup(
                "remote_sensing_preprocessing_and_thematic_interpretation"
            ),
            remote,
        )
        self.assertIsNotNone(survey)
        self.assertIsNotNone(validation)
        self.assertIsNotNone(remote)

        assert survey is not None
        assert validation is not None
        assert remote is not None

        self.assertTrue(survey.freeze_ready)
        self.assertTrue(survey.public_mainline_ready)
        self.assertEqual(
            survey.workspace_asset_keys,
            (
                "crs_registry::EPSG:4490",
                "crs_registry::HALA:CGCS2000_GK_CM114E",
                "crs_registry::EPSG:4326",
                "crs_registry::EPSG:3857",
                "survey_area_template::national_land_survey_topographic_mapping",
                "dem_layer_cache::dem_cache_national_survey",
            ),
        )
        self.assertEqual(
            survey.internal_validation_chain_ids,
            ("ellipsoid_geodesic_cgcs2000_mainline",),
        )
        self.assertEqual(
            survey.reference_relation_ids,
            (
                "relation_arcgis_repository_workflow",
                "relation_qgis_template_assets",
            ),
        )
        self.assertEqual(survey.public_sample_ids, ("national_survey_control_pack",))
        self.assertEqual(survey.bridge_dependency_ids, ())

        self.assertTrue(validation.freeze_ready)
        self.assertEqual(
            validation.format_route_ids,
            ("survey_area_template:urban_road_network_navigation",),
        )
        self.assertEqual(
            validation.reference_relation_ids,
            ("relation_gdal_vector_interop",),
        )
        self.assertEqual(
            validation.internal_validation_chain_ids,
            ("grid_correction_internal_validation_probe",),
        )
        self.assertEqual(
            validation.bridge_dependency_ids,
            ("bridge_grid_reference_sample", "bridge_filegdb_boundary_probe"),
        )
        self.assertEqual(
            validation.public_sample_ids,
            ("vector_raster_overlay_pack", "filegdb_precision_boundary"),
        )
        self.assertEqual(validation.blocking_reasons, ())

        self.assertTrue(remote.freeze_ready)
        self.assertTrue(remote.task_traceability_ready)
        self.assertTrue(remote.temporal_reference_aligned)
        self.assertEqual(
            remote.public_execution_chain_ids,
            ("projection_pipeline_national_survey_mainline",),
        )
        self.assertEqual(
            remote.internal_validation_chain_ids,
            (
                "seven_parameter_urban_navigation_alignment",
                "hardware_promotion_imagery_performance_closure",
            ),
        )
        self.assertEqual(
            remote.task_trace_report_ids,
            (
                "rs_orthorectify_national_survey_block",
                "rs_urban_road_network_update",
            ),
        )
        self.assertEqual(
            remote.public_sample_ids,
            ("national_survey_control_pack", "urban_navigation_change_pack"),
        )
        self.assertEqual(
            remote.reference_relation_ids,
            (
                "relation_arcgis_projection_pipeline",
                "relation_gdal_imagery_interop",
            ),
        )
        self.assertIn("reuse_runtime_error_model", remote.shared_reuse_ids)
        self.assertIn("reuse_scheduler_and_hardware_promotion", remote.shared_reuse_ids)
        self.assertEqual(remote.blocking_reasons, ())

    def test_workflow_freeze_record_formatter_freezes_viewable_text_contract(self) -> None:
        remote = crs_workflow_freeze_record_lookup(
            "remote_sensing_preprocessing_and_thematic_interpretation"
        )

        self.assertIsNotNone(remote)
        assert remote is not None

        workflow_text = crs_workflow_freeze_record_format(remote)
        self.assertEqual(
            package_crs_workflow_freeze_record_format(remote.workflow_id),
            workflow_text,
        )
        self.assertIn(
            "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation\n",
            workflow_text,
        )
        self.assertIn(
            "format_route_ids=survey_area_template:remote_sensing_interpretation_block;"
            "remote_task_sheet:rs_orthorectify_national_survey_block;"
            "remote_task_sheet:rs_urban_road_network_update\n",
            workflow_text,
        )
        self.assertIn(
            "temporal_contract_ids=survey_area_template::remote_sensing_interpretation_block;"
            "remote_sensing_task_sheet::rs_orthorectify_national_survey_block;"
            "remote_sensing_task_sheet::rs_urban_road_network_update\n",
            workflow_text,
        )
        self.assertIn(
            "public_sample_ids=national_survey_control_pack;urban_navigation_change_pack\n",
            workflow_text,
        )
        self.assertIn("public_mainline_ready=1\n", workflow_text)
        self.assertIn("temporal_reference_aligned=1\n", workflow_text)
        self.assertIn("blocking_reasons=\n", workflow_text)

    def test_workspace_entry_and_asset_formatters_freeze_workspace_view_contract(self) -> None:
        entry_text = crs_workspace_entry_format("workspace_entry.geometry.coordinate_reference_system")
        self.assertEqual(
            package_crs_workspace_entry_format("workspace_entry.geometry.coordinate_reference_system"),
            entry_text,
        )
        self.assertIn("entry_id=workspace_entry.geometry.coordinate_reference_system\n", entry_text)
        self.assertIn("view_modes=view;reuse;compare;archive\n", entry_text)
        self.assertIn("workspace_asset_count=12\n", entry_text)
        self.assertIn("compare_ready_asset_count=12\n", entry_text)
        self.assertIn("archive_ready_asset_count=12\n", entry_text)
        self.assertIn("all_workspace_assets_compare_ready=1\n", entry_text)
        self.assertIn(
            "formal_asset_manifest_keys=foundation_packet;foundation_freeze_manifest;workspace_entry;"
            "registry_catalog;registry_compare_pairs;survey_area_templates;"
            "remote_sensing_task_sheets;dem_layer_caches;execution_chains;bridge_plans;"
            "promotion_plans;workspace_assets;temporal_reference_contracts\n",
            entry_text,
        )
        self.assertIn(
            "acceptance_report_source=src/hala/geometry/assets/crs_foundation_freeze_manifest.json\n",
            entry_text,
        )
        self.assertIn("crs_workspace_entry_format", geometry_package.__all__)

        asset_text = crs_workspace_asset_format(
            "remote_sensing_task_sheet",
            "rs_urban_road_network_update",
        )
        self.assertEqual(
            package_crs_workspace_asset_format(
                "remote_sensing_task_sheet",
                "rs_urban_road_network_update",
            ),
            asset_text,
        )
        self.assertIn(
            "object_key=remote_sensing_task_sheet::rs_urban_road_network_update\n",
            asset_text,
        )
        self.assertIn("object_type=remote_sensing_task_sheet\n", asset_text)
        self.assertIn("object_id=rs_urban_road_network_update\n", asset_text)
        self.assertIn("commitment=public_mainline\n", asset_text)
        self.assertIn(
            "reuse_workflows=remote_sensing_preprocessing_and_thematic_interpretation\n",
            asset_text,
        )
        self.assertIn(
            "integration_targets=desktop_shell.workspace;task_scheduler;project_space\n",
            asset_text,
        )
        self.assertIn("compare_anchor=EPSG:4490\n", asset_text)
        self.assertIn(
            "archive_scope=Remote sensing preprocessing and thematic interpretation\n",
            asset_text,
        )
        self.assertIn(
            "trace_anchor=remote_sensing_assets/task_sheets/rs_urban_road_network_update\n",
            asset_text,
        )

    def test_temporal_reference_contract_formatter_freezes_viewable_text_contract(self) -> None:
        task_contract = crs_temporal_reference_contract_lookup(
            "remote_sensing_task_sheet::rs_urban_road_network_update"
        )
        template_contract = crs_temporal_reference_contract_lookup(
            "survey_area_template::urban_road_network_navigation"
        )

        self.assertIsNotNone(task_contract)
        self.assertIsNotNone(template_contract)

        assert task_contract is not None
        assert template_contract is not None

        task_text = crs_temporal_reference_contract_format(task_contract["contract_id"])
        self.assertEqual(
            package_crs_temporal_reference_contract_format(task_contract["contract_id"]),
            task_text,
        )
        self.assertIn(
            "contract_id=remote_sensing_task_sheet::rs_urban_road_network_update\n",
            task_text,
        )
        self.assertIn("source_reference_epoch=2026.205\n", task_text)
        self.assertIn("target_reference_epoch=2000.000\n", task_text)
        self.assertIn(
            "alignment_status=aligned_with_registry_and_template\n",
            task_text,
        )

        template_text = crs_temporal_reference_contract_format(template_contract["contract_id"])
        self.assertIn(
            "contract_id=survey_area_template::urban_road_network_navigation\n",
            template_text,
        )
        self.assertIn("source_crs_id=\n", template_text)
        self.assertIn("source_reference_epoch=\n", template_text)
        self.assertIn("linked_dem_cache_id=dem_cache_urban_navigation\n", template_text)


if __name__ == "__main__":
    unittest.main()
