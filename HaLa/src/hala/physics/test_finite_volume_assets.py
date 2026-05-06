import json
import tempfile
import unittest
from unittest import mock

from hala.physics import (
    FiniteVolumeSharedFoundationAlignment,
    finite_volume_commitment_diagnostic_find,
    finite_volume_commitment_diagnostics,
    finite_volume_commitment_promotion_path_find,
    finite_volume_commitment_promotion_paths,
    finite_volume_acceptance_suite,
    finite_volume_acceptance_thresholds,
    finite_volume_control_volume_object_find,
    finite_volume_discretization_record_find,
    finite_volume_external_bridge_policy,
    finite_volume_external_bridge_policy_find,
    finite_volume_field_cache_pack_find,
    finite_volume_field_cache_packs,
    finite_volume_formal_object_find,
    finite_volume_flux_table_find,
    finite_volume_interpretation_report_find,
    finite_volume_regression_sample_pack_find,
    finite_volume_foundation_commitment_ledger,
    finite_volume_foundation_manifest,
    finite_volume_result_object_pack_find,
    finite_volume_result_object_packs,
    finite_volume_foundation_readiness,
    finite_volume_shared_foundation_alignment,
    finite_volume_shared_recovery_points,
    finite_volume_stage_deliverable_find,
    finite_volume_template_asset_find,
    finite_volume_workspace_entry,
    hala_physics_fv_commitment_diagnostic_find,
    hala_physics_fv_commitment_diagnostics,
    hala_physics_fv_commitment_promotion_path_find,
    hala_physics_fv_commitment_promotion_paths,
    hala_physics_fv_archive_foundation,
    hala_physics_fv_archive_validation_report,
    hala_physics_fv_asset,
    hala_physics_fv_generated_asset_bundle,
    hala_physics_fv_assets,
    hala_physics_fv_live_asset_bundle,
    hala_physics_fv_live_asset_sync_report,
    hala_physics_fv_package_document,
    hala_physics_fv_package_document_read,
    hala_physics_fv_package_documents,
    hala_physics_fv_control_volume_object_find,
    hala_physics_fv_discretization_record_find,
    hala_physics_fv_external_bridge_policy_find,
    hala_physics_fv_foundation_asset_document,
    hala_physics_fv_foundation_asset_document_read,
    hala_physics_fv_foundation_asset_documents,
    hala_physics_fv_foundation_asset_status,
    hala_physics_fv_foundation_freeze_contract_report,
    hala_physics_fv_interpretation_report_find,
    hala_physics_fv_load_foundation_manifest,
    hala_physics_fv_load_foundation_commitment_ledger,
    hala_physics_fv_load_acceptance_thresholds,
    hala_physics_fv_load_foundation_readiness,
    hala_physics_fv_load_control_volume_object,
    hala_physics_fv_load_control_volume_object_by_asset_path,
    hala_physics_fv_load_discretization_record,
    hala_physics_fv_load_discretization_record_by_asset_path,
    hala_physics_fv_load_field_cache_pack_by_asset_path,
    hala_physics_fv_load_flux_table,
    hala_physics_fv_load_flux_table_by_asset_path,
    hala_physics_fv_load_formal_object_by_asset_path,
    hala_physics_fv_load_regression_sample_pack_by_asset_path,
    hala_physics_fv_load_interpretation_report,
    hala_physics_fv_load_interpretation_report_by_asset_path,
    hala_physics_fv_load_result_object_pack_by_asset_path,
    hala_physics_fv_load_stage_deliverable_by_asset_path,
    hala_physics_fv_load_template_asset_by_asset_path,
    hala_physics_fv_asset_path,
    hala_physics_fv_field_cache_pack_find,
    hala_physics_fv_shared_foundation_alignment,
    hala_physics_fv_flux_table_find,
    hala_physics_fv_regression_sample_pack_find,
    hala_physics_fv_regression_sample_packs,
    hala_physics_fv_result_object_pack_find,
    hala_physics_fv_topic_shell_document,
    hala_physics_fv_topic_shell_document_read,
    hala_physics_fv_topic_shell_document_status,
    hala_physics_fv_topic_shell_documents,
)
import hala.physics.finite_volume as finite_volume_module


class PhysicsFiniteVolumeAssetLoaderTests(unittest.TestCase):
    def test_shared_foundation_alignment_is_public_at_top_level(self):
        alignment = finite_volume_shared_foundation_alignment()

        self.assertIsInstance(alignment, FiniteVolumeSharedFoundationAlignment)
        self.assertEqual(
            alignment.to_dict(),
            finite_volume_module.finite_volume_shared_foundation_alignment().to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_shared_foundation_alignment().to_dict(),
            alignment.to_dict(),
        )
        self.assertEqual(
            alignment.runtime_error_model,
            "hala.core.foundation.DiagnosticRecord",
        )
        self.assertEqual(
            alignment.allocator_and_object_pool,
            "hala_alloc and hala_free aligned field buffer group",
        )
        self.assertEqual(
            alignment.array_tensor_sparse_container,
            "cell and face payloads stay tensor-aligned without private shared-operator exits",
        )
        self.assertEqual(
            alignment.numeric_special_core,
            "transport coefficients and reference metrics stay inside the shared numeric core boundary",
        )

    def test_asset_threshold_and_readiness_loaders_match_live_builder(self):
        thresholds = hala_physics_fv_load_acceptance_thresholds()
        readiness = hala_physics_fv_load_foundation_readiness()

        self.assertEqual(
            thresholds.to_dict(),
            finite_volume_acceptance_thresholds().to_dict(),
        )
        self.assertEqual(
            readiness.to_dict(),
            finite_volume_foundation_readiness().to_dict(),
        )
        self.assertEqual(
            thresholds.functionality_completeness.required_frozen_objects,
            (
                "control_volume_object",
                "flux_table",
                "discretization_record",
                "interpretation_report",
            ),
        )
        self.assertEqual(
            thresholds.functionality_completeness.required_workspace_route_targets,
            (
                "unified_desktop_shell_workspace",
                "unified_task_scheduler",
                "unified_project_engineering_space",
            ),
        )
        self.assertEqual(
            thresholds.foundation_freeze_alignment.required_shared_recovery_point_ids,
            tuple(
                item.recovery_id for item in finite_volume_shared_recovery_points()
            ),
        )
        self.assertEqual(readiness.current_stage.value, "foundation_freeze")
        self.assertEqual(readiness.promotion_target.value, "first_usable_capability")
        self.assertTrue(readiness.promotion_ready)
        self.assertEqual(readiness.blocking_items, ())
        self.assertTrue(all(readiness.gate_statuses.values()))
        self.assertEqual(
            tuple(item.code for item in readiness.diagnostics),
            ("HALA_PHYSICS_FV_PROMOTION_READY",),
        )

    def test_asset_commitment_ledger_matches_live_builder(self):
        self.assertEqual(
            hala_physics_fv_load_foundation_commitment_ledger().to_dict(),
            finite_volume_foundation_commitment_ledger().to_dict(),
        )

    def test_asset_commitment_ledger_binds_external_bridge_exit_plan_to_promotion_rule(self):
        ledger = hala_physics_fv_load_foundation_commitment_ledger()
        promotion_path = next(
            path
            for path in ledger.promotion_paths
            if path.capability_id == "external_bridge_exit_plan"
        )

        self.assertEqual(ledger.stage.value, "foundation_freeze")
        self.assertEqual(
            promotion_path.promotion_rule_ids,
            ("foundation_freeze_to_first_usable_capability",),
        )
        self.assertFalse(
            any(
                diagnostic.code == "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND"
                and diagnostic.context.get("capability_id")
                == "external_bridge_exit_plan"
                for diagnostic in ledger.diagnostics
            )
        )

    def test_package_commitment_helpers_match_ledger_exports(self):
        ledger = finite_volume_foundation_commitment_ledger()
        promotion_path = finite_volume_commitment_promotion_path_find(
            "external_bridge_exit_plan"
        )
        diagnostic = finite_volume_commitment_diagnostic_find(
            "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
            capability_id="external_bridge_exit_plan",
        )

        self.assertIsNotNone(promotion_path)
        self.assertIsNone(diagnostic)
        self.assertEqual(
            tuple(path.capability_id for path in finite_volume_commitment_promotion_paths()),
            tuple(path.capability_id for path in ledger.promotion_paths),
        )
        self.assertEqual(
            tuple(item.code for item in finite_volume_commitment_diagnostics()),
            tuple(item.code for item in ledger.diagnostics),
        )
        self.assertEqual(
            hala_physics_fv_commitment_promotion_paths(),
            finite_volume_commitment_promotion_paths(),
        )
        self.assertEqual(
            hala_physics_fv_commitment_diagnostics(),
            finite_volume_commitment_diagnostics(),
        )
        self.assertEqual(
            hala_physics_fv_commitment_promotion_path_find("external_bridge_exit_plan"),
            promotion_path,
        )
        self.assertEqual(
            hala_physics_fv_commitment_diagnostic_find(
                "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
                capability_id="external_bridge_exit_plan",
            ),
            diagnostic,
        )
        self.assertEqual(
            promotion_path.current_commitment.value,
            "internal_validation",
        )
        self.assertEqual(
            promotion_path.promotion_rule_ids,
            ("foundation_freeze_to_first_usable_capability",),
        )

    def test_external_bridge_policy_uses_canonical_bridge_ids_and_legacy_aliases(self):
        policy_map = {
            item.bridge_id: item.policy for item in finite_volume_external_bridge_policy()
        }

        self.assertEqual(
            policy_map["openfoam_threshold_bridge"],
            "capability_bar_and_template_reference_only",
        )
        self.assertEqual(
            policy_map["mesh_format_ingress_bridge"],
            "temporary_bridge_with_exit_plan",
        )
        self.assertEqual(
            finite_volume_external_bridge_policy_find("openfoam_threshold_bridge"),
            finite_volume_external_bridge_policy_find("openfoam"),
        )
        self.assertEqual(
            hala_physics_fv_external_bridge_policy_find("mesh_format_ingress_bridge"),
            hala_physics_fv_external_bridge_policy_find("mesh_format_bridge"),
        )

    def test_live_asset_sync_report_passes_for_frozen_foundation_assets(self):
        report = hala_physics_fv_live_asset_sync_report()

        self.assertEqual(report["gate_id"], "foundation_asset_sync")
        self.assertEqual(report["stage"], "foundation_freeze")
        self.assertEqual(report["public_sample_count"], 3)
        self.assertEqual(report["workspace_route_count"], 3)
        self.assertEqual(report["integration_target_count"], 6)
        self.assertEqual(report["package_integration_target_count"], 3)
        self.assertEqual(report["whole_machine_target_count"], 3)
        self.assertEqual(
            report["package_integration_targets"],
            [
                "fluid_thermal_result_object_package",
                "solver_and_field_cache_package",
                "industrial_case_and_public_regression_package",
            ],
        )
        self.assertEqual(
            report["whole_machine_targets"],
            [
                "unified_desktop_shell_workspace",
                "unified_task_scheduler",
                "unified_project_engineering_space",
            ],
        )
        self.assertTrue(report["passes"])
        self.assertEqual(report["added_count"], 0)
        self.assertEqual(report["removed_count"], 0)
        self.assertEqual(report["changed_count"], 0)

    def test_foundation_freeze_contract_report_covers_formal_objects_and_routes(self):
        report = hala_physics_fv_foundation_freeze_contract_report()

        self.assertEqual(report["gate_id"], "foundation_freeze_contract")
        self.assertEqual(report["stage"], "foundation_freeze")
        self.assertTrue(report["promotion_ready"])
        self.assertTrue(report["sync_passes"])
        self.assertTrue(report["passes"])
        self.assertEqual(report["sample_count"], 3)
        self.assertEqual(report["formal_object_kind_count"], 4)
        self.assertEqual(report["object_instance_count"], 12)
        self.assertEqual(report["loadable_object_instance_count"], 12)
        self.assertEqual(report["object_load_errors"], [])
        self.assertEqual(report["package_document_count"], 21)
        self.assertEqual(report["package_document_in_sync_count"], 21)
        self.assertEqual(report["topic_shell_document_count"], 3)
        self.assertEqual(report["topic_shell_document_in_sync_count"], 3)
        self.assertEqual(report["foundation_asset_count"], 8)
        self.assertEqual(report["foundation_asset_in_sync_count"], 8)
        self.assertEqual(report["workspace_route_count"], 3)
        self.assertEqual(report["integration_target_count"], 6)
        self.assertEqual(report["whole_machine_target_count"], 3)
        self.assertEqual(
            report["whole_machine_targets"],
            [
                "unified_desktop_shell_workspace",
                "unified_task_scheduler",
                "unified_project_engineering_space",
            ],
        )

    def test_generated_asset_bundle_preserves_regeneration_surface(self):
        generated_bundle = hala_physics_fv_generated_asset_bundle()
        live_bundle = hala_physics_fv_live_asset_bundle()
        frozen_assets = hala_physics_fv_assets()

        self.assertEqual(live_bundle, frozen_assets)
        self.assertEqual(set(generated_bundle), set(frozen_assets))
        self.assertEqual(
            generated_bundle["foundation_packet"],
            finite_volume_module.finite_volume_foundation_packet().to_dict(),
        )
        self.assertEqual(
            generated_bundle["workspace_entry"],
            finite_volume_workspace_entry().to_dict(),
        )
        self.assertEqual(
            generated_bundle["finite_volume_foundation_freeze_manifest"],
            finite_volume_foundation_manifest(),
        )

    def test_foundation_manifest_exposes_top_level_manifest_diagnostics(self):
        manifest = hala_physics_fv_load_foundation_manifest()
        live_manifest = finite_volume_foundation_manifest()
        expected_codes = [
            "HALA_PHYSICS_FV_ASSET_CATALOG_READY",
            "HALA_PHYSICS_FV_WORKSPACE_ENTRY_READY",
            "HALA_PHYSICS_FV_FOUNDATION_MANIFEST_READY",
        ]

        self.assertEqual(
            [item["code"] for item in manifest["diagnostics"]],
            expected_codes,
        )
        self.assertEqual(
            [item["code"] for item in live_manifest["diagnostics"]],
            expected_codes,
        )
        self.assertEqual(manifest["diagnostics"][0]["context"]["asset_count"], 8)
        self.assertEqual(
            manifest["diagnostics"][1]["context"]["public_sample_count"],
            3,
        )
        self.assertEqual(
            live_manifest["diagnostics"][2]["context"]["regression_sample_pack_count"],
            3,
        )

    def test_live_foundation_manifest_embeds_topic_shell_documents_for_workflow_boundaries(self):
        live_manifest = finite_volume_foundation_manifest()
        topic_shell_documents = live_manifest["topic_shell_documents"]

        self.assertEqual(
            set(topic_shell_documents),
            {
                "fluid_object_modeling_and_boundary_confirmation",
                "mesh_asset_and_material_loading",
                "solver_strategy_and_turbulence_configuration",
            },
        )
        self.assertEqual(
            topic_shell_documents["mesh_asset_and_material_loading"]["asset_path"],
            "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json",
        )
        self.assertEqual(
            topic_shell_documents["mesh_asset_and_material_loading"]["sample_ids"],
            ["research_mesh_import_boundary_reproduction"],
        )
        self.assertEqual(
            live_manifest["archive_targets"]["topic_shell_root"],
            "topic_shells",
        )
        self.assertEqual(
            live_manifest["diagnostics"][2]["context"]["topic_shell_document_count"],
            3,
        )

    def test_topic_shell_document_helpers_cover_live_and_archived_workflow_shells(self):
        live_documents = hala_physics_fv_topic_shell_documents()
        mesh_shell = live_documents["mesh_asset_and_material_loading"]

        self.assertEqual(
            set(live_documents),
            {
                "fluid_object_modeling_and_boundary_confirmation",
                "mesh_asset_and_material_loading",
                "solver_strategy_and_turbulence_configuration",
            },
        )
        self.assertEqual(
            hala_physics_fv_topic_shell_document(mesh_shell["asset_path"]),
            mesh_shell,
        )
        self.assertEqual(
            json.loads(
                hala_physics_fv_topic_shell_document_read(mesh_shell["asset_path"])
            ),
            mesh_shell,
        )
        live_status = hala_physics_fv_topic_shell_document_status(
            mesh_shell["asset_path"]
        )
        self.assertIsNotNone(live_status)
        assert live_status is not None
        self.assertTrue(live_status["exists"])
        self.assertTrue(live_status["in_sync"])
        self.assertEqual(live_status["resolved_path"], mesh_shell["asset_path"])
        self.assertEqual(
            live_status["actual_digest"],
            live_status["expected_digest"],
        )

        with tempfile.TemporaryDirectory() as archive_root:
            hala_physics_fv_archive_foundation(archive_root)
            self.assertEqual(
                hala_physics_fv_topic_shell_documents(root=archive_root),
                live_documents,
            )
            self.assertEqual(
                hala_physics_fv_topic_shell_document(
                    mesh_shell["asset_path"],
                    root=archive_root,
                ),
                mesh_shell,
            )
            self.assertEqual(
                json.loads(
                    hala_physics_fv_topic_shell_document_read(
                        mesh_shell["asset_path"],
                        root=archive_root,
                    )
                ),
                mesh_shell,
            )
            archived_status = hala_physics_fv_topic_shell_document_status(
                mesh_shell["asset_path"],
                root=archive_root,
            )
            self.assertIsNotNone(archived_status)
            assert archived_status is not None
            self.assertTrue(archived_status["exists"])
            self.assertTrue(archived_status["in_sync"])
            self.assertEqual(
                archived_status["actual_digest"],
                archived_status["expected_digest"],
            )

        self.assertIsNone(hala_physics_fv_topic_shell_document("missing_topic_shell"))
        self.assertIsNone(
            hala_physics_fv_topic_shell_document_status("missing_topic_shell")
        )
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume topic shell document",
        ):
            hala_physics_fv_topic_shell_document_read("missing_topic_shell")

    def test_foundation_asset_document_helpers_follow_frozen_asset_paths(self):
        packet = hala_physics_fv_asset("foundation_packet")
        manifest = hala_physics_fv_asset("finite_volume_foundation_freeze_manifest")
        workspace_entry = hala_physics_fv_asset("workspace_entry")
        documents = hala_physics_fv_foundation_asset_documents()

        foundation_path = "foundation_packet.json"
        manifest_path = "assets/control_volume_finite_volume_foundation_freeze.json"
        workspace_path = "workspace_entry.json"

        self.assertEqual(documents[foundation_path], packet)
        self.assertEqual(
            hala_physics_fv_foundation_asset_document(foundation_path),
            packet,
        )
        self.assertEqual(
            hala_physics_fv_foundation_asset_document(
                hala_physics_fv_asset_path("foundation_packet")
            ),
            packet,
        )
        self.assertEqual(documents[manifest_path], manifest)
        self.assertEqual(
            hala_physics_fv_foundation_asset_document(manifest_path),
            manifest,
        )
        self.assertEqual(documents[workspace_path], workspace_entry)
        self.assertEqual(
            hala_physics_fv_foundation_asset_document(workspace_path),
            workspace_entry,
        )

        foundation_status = hala_physics_fv_foundation_asset_status(foundation_path)
        manifest_status = hala_physics_fv_foundation_asset_status(manifest_path)
        workspace_status = hala_physics_fv_foundation_asset_status(workspace_path)
        self.assertIsNotNone(foundation_status)
        self.assertIsNotNone(manifest_status)
        self.assertIsNotNone(workspace_status)
        assert foundation_status is not None
        assert manifest_status is not None
        assert workspace_status is not None
        self.assertTrue(foundation_status["exists"])
        self.assertTrue(manifest_status["exists"])
        self.assertTrue(workspace_status["exists"])
        self.assertTrue(foundation_status["in_sync"])
        self.assertTrue(manifest_status["in_sync"])
        self.assertTrue(workspace_status["in_sync"])

        self.assertEqual(
            json.loads(hala_physics_fv_foundation_asset_document_read(foundation_path)),
            documents[foundation_path],
        )
        self.assertEqual(
            json.loads(hala_physics_fv_foundation_asset_document_read(workspace_path)),
            documents[workspace_path],
        )

        self.assertIsNone(hala_physics_fv_foundation_asset_document("missing_asset"))
        self.assertIsNone(hala_physics_fv_foundation_asset_status("missing_asset"))
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume foundation asset document",
        ):
            hala_physics_fv_foundation_asset_document_read("missing_asset")

    def test_package_document_helpers_cover_frozen_pack_assets(self):
        regression_pack = hala_physics_fv_asset(
            "control_volume_scalar_transport_teaching_sample"
        )
        result_pack = regression_pack["result_object_pack"]
        field_cache_pack = regression_pack["field_cache_pack"]
        documents = hala_physics_fv_package_documents()

        self.assertEqual(len(documents), 9)
        self.assertEqual(documents[result_pack["asset_path"]], result_pack)
        self.assertEqual(documents[field_cache_pack["asset_path"]], field_cache_pack)
        self.assertEqual(documents[regression_pack["asset_path"]], regression_pack)
        self.assertEqual(
            hala_physics_fv_package_document(result_pack["asset_path"]),
            result_pack,
        )
        self.assertEqual(
            hala_physics_fv_package_document(f"{field_cache_pack['asset_path']}.json"),
            field_cache_pack,
        )
        self.assertEqual(
            hala_physics_fv_package_document(regression_pack["asset_path"]),
            regression_pack,
        )
        self.assertEqual(
            json.loads(hala_physics_fv_package_document_read(result_pack["asset_path"])),
            documents[result_pack["asset_path"]],
        )
        self.assertIsNone(hala_physics_fv_package_document("missing_package"))
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume package document",
        ):
            hala_physics_fv_package_document_read("missing_package")

    def test_package_asset_path_loaders_restore_typed_packs_from_live_and_archive_documents(self):
        case_id = "teaching_scalar_transport_1d"
        result_pack = finite_volume_result_object_pack_find(case_id)
        field_cache_pack = finite_volume_field_cache_pack_find(case_id)
        regression_pack = finite_volume_regression_sample_pack_find(case_id)

        self.assertIsNotNone(result_pack)
        self.assertIsNotNone(field_cache_pack)
        self.assertIsNotNone(regression_pack)
        assert result_pack is not None
        assert field_cache_pack is not None
        assert regression_pack is not None

        self.assertEqual(
            hala_physics_fv_load_result_object_pack_by_asset_path(
                f"{result_pack.asset_path}.json"
            ).to_dict(),
            result_pack.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_field_cache_pack_by_asset_path(
                field_cache_pack.asset_path
            ).to_dict(),
            field_cache_pack.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_regression_sample_pack_by_asset_path(
                regression_pack.asset_path
            ).to_dict(),
            regression_pack.to_dict(),
        )

        with tempfile.TemporaryDirectory() as archive_root:
            hala_physics_fv_archive_foundation(archive_root)
            self.assertEqual(
                hala_physics_fv_load_result_object_pack_by_asset_path(
                    result_pack.asset_path,
                    root=archive_root,
                ).to_dict(),
                result_pack.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_field_cache_pack_by_asset_path(
                    field_cache_pack.asset_path,
                    root=archive_root,
                ).to_dict(),
                field_cache_pack.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_regression_sample_pack_by_asset_path(
                    regression_pack.asset_path,
                    root=archive_root,
                ).to_dict(),
                regression_pack.to_dict(),
            )

        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume result-object pack asset",
        ):
            hala_physics_fv_load_result_object_pack_by_asset_path(
                field_cache_pack.asset_path
            )
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume regression-sample pack asset",
        ):
            hala_physics_fv_load_regression_sample_pack_by_asset_path("missing_package")

    def test_nested_package_asset_path_loaders_restore_typed_objects_from_live_and_archive_documents(self):
        case_id = "teaching_scalar_transport_1d"
        result_pack = finite_volume_result_object_pack_find(case_id)
        field_cache_pack = finite_volume_field_cache_pack_find(case_id)

        self.assertIsNotNone(result_pack)
        self.assertIsNotNone(field_cache_pack)
        assert result_pack is not None
        assert field_cache_pack is not None

        control_volume = result_pack.control_volume_object
        interpretation_report = result_pack.interpretation_report
        flux_table = field_cache_pack.flux_table
        discretization_record = field_cache_pack.discretization_record

        self.assertEqual(
            control_volume.asset_path,
            f"fluid_thermal_result_object_package/control_volume_object/{case_id}",
        )
        self.assertEqual(
            flux_table.asset_path,
            f"solver_and_field_cache_package/flux_table/{case_id}",
        )
        self.assertEqual(
            discretization_record.asset_path,
            f"solver_and_field_cache_package/discretization_record/{case_id}",
        )
        self.assertEqual(
            interpretation_report.asset_path,
            f"fluid_thermal_result_object_package/interpretation_report/{case_id}",
        )

        self.assertEqual(
            hala_physics_fv_load_control_volume_object_by_asset_path(
                f"{control_volume.asset_path}.json"
            ).to_dict(),
            control_volume.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_flux_table_by_asset_path(flux_table.asset_path).to_dict(),
            flux_table.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_discretization_record_by_asset_path(
                discretization_record.asset_path
            ).to_dict(),
            discretization_record.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_interpretation_report_by_asset_path(
                interpretation_report.asset_path
            ).to_dict(),
            interpretation_report.to_dict(),
        )

        with tempfile.TemporaryDirectory() as archive_root:
            hala_physics_fv_archive_foundation(archive_root)
            self.assertEqual(
                hala_physics_fv_load_control_volume_object_by_asset_path(
                    control_volume.asset_path,
                    root=archive_root,
                ).to_dict(),
                control_volume.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_flux_table_by_asset_path(
                    flux_table.asset_path,
                    root=archive_root,
                ).to_dict(),
                flux_table.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_discretization_record_by_asset_path(
                    discretization_record.asset_path,
                    root=archive_root,
                ).to_dict(),
                discretization_record.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_interpretation_report_by_asset_path(
                    interpretation_report.asset_path,
                    root=archive_root,
                ).to_dict(),
                interpretation_report.to_dict(),
            )

        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume control-volume object asset",
        ):
            hala_physics_fv_load_control_volume_object_by_asset_path(
                field_cache_pack.asset_path
            )
        with self.assertRaisesRegex(KeyError, "unknown finite-volume flux-table asset"):
            hala_physics_fv_load_flux_table_by_asset_path("missing_flux_table")
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume discretization-record asset",
        ):
            hala_physics_fv_load_discretization_record_by_asset_path(
                result_pack.asset_path
            )
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume interpretation-report asset",
        ):
            hala_physics_fv_load_interpretation_report_by_asset_path(
                "missing_interpretation_report"
            )

    def test_sample_loaders_restore_nested_objects_from_frozen_packs(self):
        case_id = "teaching_scalar_transport_1d"
        result_pack = finite_volume_result_object_pack_find(case_id)
        field_cache_pack = finite_volume_field_cache_pack_find(case_id)

        self.assertIsNotNone(result_pack)
        self.assertIsNotNone(field_cache_pack)
        assert result_pack is not None
        assert field_cache_pack is not None

        self.assertEqual(
            hala_physics_fv_load_control_volume_object(case_id).to_dict(),
            result_pack.control_volume_object.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_control_volume_object(case_id).asset_path,
            f"fluid_thermal_result_object_package/control_volume_object/{case_id}",
        )
        self.assertEqual(
            hala_physics_fv_load_flux_table(case_id).to_dict(),
            field_cache_pack.flux_table.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_flux_table(case_id).asset_path,
            f"solver_and_field_cache_package/flux_table/{case_id}",
        )
        self.assertEqual(
            hala_physics_fv_load_discretization_record(case_id).to_dict(),
            field_cache_pack.discretization_record.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_discretization_record(case_id).asset_path,
            f"solver_and_field_cache_package/discretization_record/{case_id}",
        )
        self.assertEqual(
            hala_physics_fv_load_interpretation_report(case_id).to_dict(),
            result_pack.interpretation_report.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_interpretation_report(case_id).asset_path,
            f"fluid_thermal_result_object_package/interpretation_report/{case_id}",
        )

        with self.assertRaisesRegex(KeyError, "unknown finite-volume sample id"):
            hala_physics_fv_load_control_volume_object("missing_sample")
        with self.assertRaisesRegex(KeyError, "unknown finite-volume sample id"):
            hala_physics_fv_load_flux_table("missing_sample")
        with self.assertRaisesRegex(KeyError, "unknown finite-volume sample id"):
            hala_physics_fv_load_discretization_record("missing_sample")
        with self.assertRaisesRegex(KeyError, "unknown finite-volume sample id"):
            hala_physics_fv_load_interpretation_report("missing_sample")

    def test_foundation_asset_path_loaders_restore_typed_objects_from_live_and_archive_packet(self):
        formal_object = finite_volume_formal_object_find("control_volume_object")
        template_asset = finite_volume_template_asset_find("control_volume_teaching_sample")
        stage_deliverable = finite_volume_stage_deliverable_find("foundation_function_contracts")

        self.assertIsNotNone(formal_object)
        self.assertIsNotNone(template_asset)
        self.assertIsNotNone(stage_deliverable)
        assert formal_object is not None
        assert template_asset is not None
        assert stage_deliverable is not None

        self.assertEqual(
            hala_physics_fv_load_formal_object_by_asset_path(
                f"{formal_object.asset_path}.json"
            ).to_dict(),
            formal_object.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_template_asset_by_asset_path(
                template_asset.asset_path
            ).to_dict(),
            template_asset.to_dict(),
        )
        self.assertEqual(
            hala_physics_fv_load_stage_deliverable_by_asset_path(
                stage_deliverable.asset_path
            ).to_dict(),
            stage_deliverable.to_dict(),
        )

        with tempfile.TemporaryDirectory() as archive_root:
            hala_physics_fv_archive_foundation(archive_root)
            self.assertEqual(
                hala_physics_fv_load_formal_object_by_asset_path(
                    formal_object.asset_path,
                    root=archive_root,
                ).to_dict(),
                formal_object.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_template_asset_by_asset_path(
                    template_asset.asset_path,
                    root=archive_root,
                ).to_dict(),
                template_asset.to_dict(),
            )
            self.assertEqual(
                hala_physics_fv_load_stage_deliverable_by_asset_path(
                    stage_deliverable.asset_path,
                    root=archive_root,
                ).to_dict(),
                stage_deliverable.to_dict(),
            )

        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume formal object asset",
        ):
            hala_physics_fv_load_formal_object_by_asset_path(template_asset.asset_path)
        with self.assertRaisesRegex(
            KeyError,
            "unknown finite-volume stage deliverable asset",
        ):
            hala_physics_fv_load_stage_deliverable_by_asset_path("missing_foundation_asset")

    def test_archived_foundation_roundtrips_without_drift(self):
        with tempfile.TemporaryDirectory() as archive_root:
            written = hala_physics_fv_archive_foundation(archive_root)
            report = hala_physics_fv_archive_validation_report(archive_root)

        self.assertIn("generated_asset_bundle", written)
        self.assertIn("live_asset_sync_report", written)
        self.assertIn(
            "package_document:fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d",
            written,
        )
        self.assertIn(
            "topic_shell_document:topic_shells/mesh_asset_and_material_loading/foundation_freeze.json",
            written,
        )
        self.assertTrue(report["passes"])
        self.assertEqual(report["gate_id"], "foundation_archive_roundtrip")
        self.assertEqual(report["missing_path_count"], 0)
        self.assertTrue(report["archived_sync_passes"])
        self.assertTrue(report["sync_report_matches"])
        self.assertEqual(report["static_asset_count"], 8)
        self.assertEqual(report["live_snapshot_count"], 9)
        self.assertEqual(report["result_object_pack_count"], 3)
        self.assertEqual(report["field_cache_pack_count"], 3)
        self.assertEqual(report["regression_sample_pack_count"], 3)
        self.assertEqual(report["package_document_count"], 21)
        self.assertEqual(report["topic_shell_document_count"], 3)
        self.assertEqual(report["integration_target_count"], 6)
        self.assertEqual(report["package_integration_target_count"], 3)
        self.assertEqual(report["whole_machine_target_count"], 3)
        self.assertEqual(report["static_asset_drift"]["changed"], [])
        self.assertEqual(report["live_snapshot_drift"]["changed"], [])
        self.assertEqual(report["result_object_pack_drift"]["changed"], [])
        self.assertEqual(report["field_cache_pack_drift"]["changed"], [])
        self.assertEqual(report["regression_sample_pack_drift"]["changed"], [])
        self.assertEqual(report["package_document_drift"]["changed"], [])
        self.assertEqual(report["topic_shell_document_drift"]["changed"], [])

    def test_result_and_field_cache_packs_stay_aligned_for_same_sample(self):
        case_id = "teaching_scalar_transport_1d"
        result_pack = finite_volume_result_object_packs(case_id)[0]
        field_cache_pack = finite_volume_field_cache_packs(case_id)[0]

        self.assertEqual(result_pack.sample_id, case_id)
        self.assertEqual(field_cache_pack.sample_id, case_id)
        self.assertEqual(
            result_pack.control_volume_object.control_volume_id,
            field_cache_pack.flux_table.control_volume_id,
        )
        self.assertEqual(
            field_cache_pack.discretization_record.control_volume_id,
            result_pack.control_volume_object.control_volume_id,
        )
        self.assertEqual(
            result_pack.result_cell_count,
            len(field_cache_pack.discretization_record.updated_field),
        )
        self.assertEqual(
            result_pack.interpretation_report.control_volume_id,
            result_pack.control_volume_object.control_volume_id,
        )
        self.assertAlmostEqual(
            field_cache_pack.throughput_ratio,
            float(
                result_pack.interpretation_report.summary_metrics["throughput_ratio"]
            ),
        )

    def test_workspace_entry_keeps_public_regression_samples_routable(self):
        entry = finite_volume_workspace_entry(public_only=True)
        public_case_ids = tuple(
            case.case_id for case in finite_volume_acceptance_suite() if case.public
        )

        self.assertEqual(
            tuple(sample.sample_id for sample in entry.regression_samples),
            public_case_ids,
        )
        self.assertTrue(all(sample.public for sample in entry.regression_samples))
        for sample in entry.regression_samples:
            self.assertEqual(sample.result_object_pack.sample_id, sample.sample_id)
            self.assertEqual(sample.field_cache_pack.sample_id, sample.sample_id)
            self.assertEqual(
                sample.result_object_pack.workspace_targets,
                entry.integration_targets,
            )

    def test_result_and_field_cache_pack_functions_prefer_native_builder(self):
        case_id = "teaching_scalar_transport_1d"
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            side_effect=RuntimeError("native unavailable"),
        ):
            reference_result_pack = finite_volume_result_object_packs(case_id)[0]
            reference_field_cache_pack = finite_volume_field_cache_packs(case_id)[0]

        native_pairs = ((reference_result_pack, reference_field_cache_pack),)
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            return_value=native_pairs,
        ) as native_builder:
            result_packs = finite_volume_result_object_packs(case_id)
            field_cache_packs = finite_volume_field_cache_packs(case_id)

        self.assertIs(result_packs[0], reference_result_pack)
        self.assertIs(field_cache_packs[0], reference_field_cache_pack)
        self.assertEqual(native_builder.call_count, 2)
        native_builder.assert_any_call(case_id)

    def test_pack_find_helpers_prefer_native_direct_builders(self):
        case_id = "teaching_scalar_transport_1d"
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            side_effect=RuntimeError("native unavailable"),
        ), mock.patch.object(
            finite_volume_module,
            "_native_regression_sample_packs",
            side_effect=RuntimeError("native unavailable"),
        ):
            reference_result_pack = finite_volume_result_object_packs(case_id)[0]
            reference_field_cache_pack = finite_volume_field_cache_packs(case_id)[0]
            reference_sample_pack = finite_volume_module.finite_volume_regression_sample_packs(
                case_id
            )[0]

        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_pack",
            return_value=(reference_result_pack, reference_field_cache_pack),
        ) as native_pack_builder, mock.patch.object(
            finite_volume_module,
            "_native_regression_sample_pack",
            return_value=reference_sample_pack,
        ) as native_sample_builder, mock.patch.object(
            finite_volume_module,
            "finite_volume_result_object_packs",
            side_effect=AssertionError("fallback path should not run"),
        ), mock.patch.object(
            finite_volume_module,
            "finite_volume_field_cache_packs",
            side_effect=AssertionError("fallback path should not run"),
        ), mock.patch.object(
            finite_volume_module,
            "finite_volume_regression_sample_packs",
            side_effect=AssertionError("fallback path should not run"),
        ):
            self.assertIs(
                finite_volume_result_object_pack_find(case_id),
                reference_result_pack,
            )
            self.assertIs(
                hala_physics_fv_result_object_pack_find(case_id),
                reference_result_pack,
            )
            self.assertIs(
                finite_volume_field_cache_pack_find(case_id),
                reference_field_cache_pack,
            )
            self.assertIs(
                hala_physics_fv_field_cache_pack_find(case_id),
                reference_field_cache_pack,
            )
            self.assertIs(
                finite_volume_regression_sample_pack_find(case_id),
                reference_sample_pack,
            )
            self.assertIs(
                hala_physics_fv_regression_sample_pack_find(case_id),
                reference_sample_pack,
            )

        self.assertEqual(native_pack_builder.call_count, 4)
        self.assertEqual(native_sample_builder.call_count, 2)

    def test_pack_find_helpers_fallback_when_native_direct_builders_fail(self):
        case_id = "teaching_scalar_transport_1d"
        missing_case_id = "missing_sample"
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            side_effect=RuntimeError("native unavailable"),
        ), mock.patch.object(
            finite_volume_module,
            "_native_regression_sample_packs",
            side_effect=RuntimeError("native unavailable"),
        ):
            reference_result_pack = finite_volume_result_object_packs(case_id)[0]
            reference_field_cache_pack = finite_volume_field_cache_packs(case_id)[0]
            reference_sample_pack = finite_volume_module.finite_volume_regression_sample_packs(
                case_id
            )[0]

        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_pack",
            side_effect=RuntimeError("native unavailable"),
        ) as native_pack_builder, mock.patch.object(
            finite_volume_module,
            "_native_regression_sample_pack",
            side_effect=RuntimeError("native unavailable"),
        ) as native_sample_builder, mock.patch.object(
            finite_volume_module,
            "finite_volume_result_object_packs",
            return_value=(reference_result_pack,),
        ) as result_fallback, mock.patch.object(
            finite_volume_module,
            "finite_volume_field_cache_packs",
            return_value=(reference_field_cache_pack,),
        ) as field_fallback, mock.patch.object(
            finite_volume_module,
            "finite_volume_regression_sample_packs",
            return_value=(reference_sample_pack,),
        ) as sample_fallback:
            self.assertIs(
                finite_volume_result_object_pack_find(case_id),
                reference_result_pack,
            )
            self.assertIs(
                finite_volume_field_cache_pack_find(case_id),
                reference_field_cache_pack,
            )
            self.assertIs(
                finite_volume_regression_sample_pack_find(case_id),
                reference_sample_pack,
            )
            self.assertIsNone(finite_volume_result_object_pack_find(missing_case_id))
            self.assertIsNone(finite_volume_field_cache_pack_find(missing_case_id))
            self.assertIsNone(finite_volume_regression_sample_pack_find(missing_case_id))

        self.assertEqual(native_pack_builder.call_count, 4)
        self.assertEqual(native_sample_builder.call_count, 2)
        self.assertEqual(result_fallback.call_count, 2)
        self.assertEqual(field_fallback.call_count, 2)
        self.assertEqual(sample_fallback.call_count, 2)

    def test_nested_sample_find_helpers_prefer_native_direct_builder(self):
        case_id = "teaching_scalar_transport_1d"
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            side_effect=RuntimeError("native unavailable"),
        ):
            reference_result_pack = finite_volume_result_object_packs(case_id)[0]
            reference_field_cache_pack = finite_volume_field_cache_packs(case_id)[0]

        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_pack",
            return_value=(reference_result_pack, reference_field_cache_pack),
        ) as native_pack_builder, mock.patch.object(
            finite_volume_module,
            "finite_volume_result_object_pack_find",
            side_effect=AssertionError("fallback path should not run"),
        ), mock.patch.object(
            finite_volume_module,
            "finite_volume_field_cache_pack_find",
            side_effect=AssertionError("fallback path should not run"),
        ):
            self.assertIs(
                finite_volume_control_volume_object_find(case_id),
                reference_result_pack.control_volume_object,
            )
            self.assertIs(
                hala_physics_fv_control_volume_object_find(case_id),
                reference_result_pack.control_volume_object,
            )
            self.assertIs(
                finite_volume_flux_table_find(case_id),
                reference_field_cache_pack.flux_table,
            )
            self.assertIs(
                hala_physics_fv_flux_table_find(case_id),
                reference_field_cache_pack.flux_table,
            )
            self.assertIs(
                finite_volume_discretization_record_find(case_id),
                reference_field_cache_pack.discretization_record,
            )
            self.assertIs(
                hala_physics_fv_discretization_record_find(case_id),
                reference_field_cache_pack.discretization_record,
            )
            self.assertIs(
                finite_volume_interpretation_report_find(case_id),
                reference_result_pack.interpretation_report,
            )
            self.assertIs(
                hala_physics_fv_interpretation_report_find(case_id),
                reference_result_pack.interpretation_report,
            )

        self.assertEqual(native_pack_builder.call_count, 8)

    def test_nested_sample_find_helpers_fallback_when_native_direct_builder_fails(self):
        case_id = "teaching_scalar_transport_1d"
        missing_case_id = "missing_sample"
        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_packs",
            side_effect=RuntimeError("native unavailable"),
        ):
            reference_result_pack = finite_volume_result_object_packs(case_id)[0]
            reference_field_cache_pack = finite_volume_field_cache_packs(case_id)[0]

        def _result_pack_fallback(sample_id: str):
            if sample_id == case_id:
                return reference_result_pack
            return None

        def _field_cache_fallback(sample_id: str):
            if sample_id == case_id:
                return reference_field_cache_pack
            return None

        with mock.patch.object(
            finite_volume_module,
            "_native_result_and_field_cache_pack",
            side_effect=RuntimeError("native unavailable"),
        ) as native_pack_builder, mock.patch.object(
            finite_volume_module,
            "finite_volume_result_object_pack_find",
            side_effect=_result_pack_fallback,
        ) as result_fallback, mock.patch.object(
            finite_volume_module,
            "finite_volume_field_cache_pack_find",
            side_effect=_field_cache_fallback,
        ) as field_fallback:
            self.assertIs(
                finite_volume_control_volume_object_find(case_id),
                reference_result_pack.control_volume_object,
            )
            self.assertIs(
                finite_volume_flux_table_find(case_id),
                reference_field_cache_pack.flux_table,
            )
            self.assertIs(
                finite_volume_discretization_record_find(case_id),
                reference_field_cache_pack.discretization_record,
            )
            self.assertIs(
                finite_volume_interpretation_report_find(case_id),
                reference_result_pack.interpretation_report,
            )
            self.assertIsNone(finite_volume_control_volume_object_find(missing_case_id))
            self.assertIsNone(finite_volume_flux_table_find(missing_case_id))
            self.assertIsNone(finite_volume_discretization_record_find(missing_case_id))
            self.assertIsNone(finite_volume_interpretation_report_find(missing_case_id))

        self.assertEqual(native_pack_builder.call_count, 8)
        self.assertEqual(result_fallback.call_count, 4)
        self.assertEqual(field_fallback.call_count, 4)

    def test_workspace_entry_prefers_native_payload(self):
        foundation_packet = finite_volume_module.finite_volume_foundation_packet()
        native_samples = hala_physics_fv_regression_sample_packs(public_only=True)

        with mock.patch.object(
            finite_volume_module,
            "_native_workspace_entry_payload",
            return_value=(
                foundation_packet.workspace_entry_id,
                native_samples,
                foundation_packet.integration_targets,
            ),
        ) as native_payload:
            with mock.patch.object(
                finite_volume_module,
                "finite_volume_regression_sample_packs",
                side_effect=AssertionError("fallback path should not run"),
            ):
                entry = finite_volume_workspace_entry(public_only=True)

        native_payload.assert_called_once_with(public_only=True)
        self.assertEqual(entry.entry_id, foundation_packet.workspace_entry_id)
        self.assertEqual(entry.integration_targets, foundation_packet.integration_targets)
        self.assertEqual(entry.regression_samples, native_samples)


if __name__ == "__main__":
    unittest.main()
