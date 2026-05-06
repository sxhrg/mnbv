import json
from dataclasses import replace
from pathlib import Path
import tempfile
import unittest

from hala.circuit import (
    HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
    HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
    HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
    HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
    HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
    HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
    HalaCircuitFrozenComponent,
    hala_circuit_build_workspace_entry,
    hala_circuit_bundle_from_formal_asset_documents_json,
    hala_circuit_bundle_from_formal_asset_documents,
    hala_circuit_export_sample_formal_asset_documents_format_json,
    hala_circuit_export_sample_formal_asset_documents_json_document,
    hala_circuit_formal_asset_document,
    hala_circuit_formal_asset_document_status,
    hala_circuit_formal_asset_document_read,
    hala_circuit_formal_asset_documents,
    hala_circuit_formal_asset_documents_format_json,
    hala_circuit_formal_asset_sync_report_format,
    hala_circuit_formal_asset_sync_report_format_json,
    hala_circuit_load_builtin_bundle,
    hala_circuit_load_formal_asset_bundle,
    hala_circuit_load_formal_asset_bundle_json_document,
    hala_circuit_read_json_asset,
    hala_circuit_regression_sample_asset_path,
    hala_circuit_validate_frozen_bundle,
    hala_circuit_validate_workspace_entry,
    hala_circuit_verify_formal_asset_documents,
    hala_circuit_write_formal_asset_document,
    hala_circuit_write_formal_asset_documents,
    hala_circuit_write_formal_asset_documents_json_document,
    hala_circuit_write_formal_asset_sync_report_document,
    hala_circuit_write_formal_asset_sync_report_json_document,
    hala_circuit_write_workspace_entry,
)


class CircuitSchematicAssetTests(unittest.TestCase):
    def test_formal_asset_documents_round_trip_to_frozen_bundle(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("teaching_voltage_divider")
        documents = hala_circuit_formal_asset_documents(
            bundle,
            regression_sample_name="teaching_voltage_divider",
        )
        workspace_entry = hala_circuit_build_workspace_entry(bundle)

        rebuilt = hala_circuit_bundle_from_formal_asset_documents(
            documents,
            regression_sample_name="teaching_voltage_divider",
        )

        self.assertEqual(
            documents[HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET],
            workspace_entry.to_dict(),
        )
        self.assertEqual(rebuilt.to_dict(), bundle.to_dict())

    def test_formal_asset_documents_default_sample_path_uses_public_sample_stem(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        documents = hala_circuit_formal_asset_documents(bundle)

        self.assertIn(
            hala_circuit_regression_sample_asset_path("solver_condition_lc_startup"),
            documents,
        )
        self.assertNotIn(
            hala_circuit_regression_sample_asset_path(
                bundle.schematic.object_id
            ),
            documents,
        )

    def test_formal_asset_verify_and_report_default_sample_path_use_public_sample_stem(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        sample_path = hala_circuit_regression_sample_asset_path(
            "solver_condition_lc_startup"
        )

        with tempfile.TemporaryDirectory() as temp_dir:
            hala_circuit_write_formal_asset_documents(temp_dir, bundle)

            sync_report = hala_circuit_verify_formal_asset_documents(
                temp_dir,
                bundle,
            )
            status = hala_circuit_formal_asset_document_status(
                temp_dir,
                bundle,
                sample_path,
            )
            rendered = hala_circuit_formal_asset_sync_report_format(
                root=temp_dir,
                bundle=bundle,
            )
            rendered_json = json.loads(
                hala_circuit_formal_asset_sync_report_format_json(
                    root=temp_dir,
                    bundle=bundle,
                )
            )

        self.assertTrue(sync_report.in_sync)
        self.assertEqual(sync_report.missing_assets, ())
        self.assertEqual(sync_report.drifted_assets, ())
        self.assertIsNotNone(status)
        self.assertTrue(status.in_sync)
        self.assertEqual(status.asset_path, sample_path)
        self.assertIn("InSync: yes", rendered)
        self.assertIn(sample_path, rendered)
        self.assertTrue(rendered_json["in_sync"])
        self.assertIn(
            sample_path,
            tuple(
                item["asset_path"] for item in rendered_json["asset_statuses"]
            ),
        )

    def test_formal_asset_documents_write_and_load_preserve_bundle(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")

        with tempfile.TemporaryDirectory() as temp_dir:
            written = hala_circuit_write_formal_asset_documents(
                temp_dir,
                bundle,
                regression_sample_name="device_library_rc_filter_repro",
            )
            expected_paths = {
                HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
                HALA_CIRCUIT_TOPOLOGY_TABLE_ASSET,
                HALA_CIRCUIT_LAYOUT_RECORD_ASSET,
                HALA_CIRCUIT_EXPLANATION_CARD_ASSET,
                HALA_CIRCUIT_SOLVER_CONDITION_SNAPSHOT_ASSET,
                HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                hala_circuit_regression_sample_asset_path(
                    "device_library_rc_filter_repro"
                ),
            }

            self.assertEqual(set(written.keys()), expected_paths)
            self.assertTrue(all(path.exists() for path in written.values()))

            loaded = hala_circuit_load_formal_asset_bundle(
                temp_dir,
                regression_sample_name="device_library_rc_filter_repro",
            )

        self.assertEqual(loaded.to_dict(), bundle.to_dict())

    def test_formal_asset_documents_reject_drift_between_documents(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        documents = dict(
            hala_circuit_formal_asset_documents(
                bundle,
                regression_sample_name="solver_condition_lc_startup",
            )
        )
        schematic_payload = dict(documents[HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET])
        schematic_payload["display_name"] = "drifted display name"
        documents[HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET] = schematic_payload

        with self.assertRaisesRegex(
            ValueError,
            "formal asset documents do not describe the same frozen bundle",
        ):
            hala_circuit_bundle_from_formal_asset_documents(
                documents,
                regression_sample_name="solver_condition_lc_startup",
            )

    def test_formal_asset_documents_reject_workspace_entry_drift(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("teaching_voltage_divider")
        documents = dict(
            hala_circuit_formal_asset_documents(
                bundle,
                regression_sample_name="teaching_voltage_divider",
            )
        )
        workspace_payload = dict(documents[HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET])
        workspace_payload["route_contracts"] = list(workspace_payload["route_contracts"])
        workspace_payload["route_contracts"][0] = dict(
            workspace_payload["route_contracts"][0]
        )
        workspace_payload["route_contracts"][0]["entry_target"] = (
            "hala.workspace.drifted"
        )
        documents[HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET] = workspace_payload

        with self.assertRaisesRegex(
            ValueError,
            "formal asset documents do not describe the same frozen bundle",
        ):
            hala_circuit_bundle_from_formal_asset_documents(
                documents,
                regression_sample_name="teaching_voltage_divider",
            )

    def test_formal_asset_document_helpers_expose_workspace_and_sample_assets(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("teaching_voltage_divider")
        sample_path = hala_circuit_regression_sample_asset_path(
            "teaching_voltage_divider"
        )

        self.assertEqual(
            hala_circuit_formal_asset_document(
                bundle,
                HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                regression_sample_name="teaching_voltage_divider",
            ),
            hala_circuit_build_workspace_entry(bundle).to_dict(),
        )
        self.assertEqual(
            hala_circuit_formal_asset_document(
                bundle,
                sample_path,
                regression_sample_name="teaching_voltage_divider",
            ),
            bundle.to_dict(),
        )
        self.assertIsNone(
            hala_circuit_formal_asset_document(
                bundle,
                "rsrc/hala-circuit/missing.json",
                regression_sample_name="teaching_voltage_divider",
            )
        )

    def test_workspace_entry_projection_tracks_bundle_entry_targets(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("teaching_voltage_divider")
        custom_workspace = "hala.workspace.custom.schematic"
        custom_scheduler = "hala.scheduler.custom.circuit"
        custom_project = "hala.project.custom.circuit"
        custom_bundle = replace(
            bundle,
            schematic=replace(
                bundle.schematic,
                workspace_entry=custom_workspace,
                project_entry=custom_project,
            ),
            workspace_entry=custom_workspace,
            scheduler_entry=custom_scheduler,
            project_entry=custom_project,
        )

        entry = hala_circuit_build_workspace_entry(custom_bundle)
        route_map = {route.target: route for route in entry.route_contracts}
        diagnostics = hala_circuit_validate_workspace_entry(custom_bundle, entry)

        self.assertEqual(route_map["desktop_shell.workspace"].entry_target, custom_workspace)
        self.assertEqual(route_map["desktop_shell.workspace"].package_id, custom_bundle.result_object_package)
        self.assertEqual(route_map["task_scheduler"].entry_target, custom_scheduler)
        self.assertEqual(route_map["task_scheduler"].package_id, custom_bundle.netlist_cache_package)
        self.assertEqual(route_map["project_space"].entry_target, custom_project)
        self.assertEqual(route_map["project_space"].package_id, custom_bundle.regression_sample_package)
        self.assertEqual(
            diagnostics[-1].code,
            "HALA_CIRCUIT_WORKSPACE_ENTRY_READY",
        )

    def test_workspace_entry_write_json_carries_acceptance_and_inventory(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")

        with tempfile.TemporaryDirectory() as temp_dir:
            path = hala_circuit_write_workspace_entry(
                f"{temp_dir}/workspace-entry.json",
                bundle,
            )
            payload = hala_circuit_read_json_asset(path)

        self.assertEqual(
            payload["entry_id"],
            "workspace_entry.circuit_schematic_modeling_foundation",
        )
        self.assertIn("acceptance_evaluation", payload)
        self.assertIn("asset_inventory", payload)
        self.assertIn("diagnostics", payload)
        self.assertEqual(
            payload["route_contracts"][0]["entry_target"],
            bundle.workspace_entry,
        )
        self.assertEqual(
            payload["route_contracts"][1]["entry_target"],
            bundle.scheduler_entry,
        )
        self.assertEqual(
            payload["route_contracts"][2]["entry_target"],
            bundle.project_entry,
        )

    def test_workspace_entry_validation_rejects_route_drift(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        entry_payload = hala_circuit_build_workspace_entry(bundle).to_dict()
        entry_payload["route_contracts"][0]["entry_target"] = "hala.workspace.drifted"

        diagnostics = hala_circuit_validate_workspace_entry(bundle, entry_payload)

        self.assertEqual(
            diagnostics[0].code,
            "HALA_CIRCUIT_WORKSPACE_ENTRY_CONTRACT_DRIFT",
        )
        self.assertIn("route_contracts", diagnostics[0].context["drifted_sections"])

    def test_solver_condition_builtin_bundle_keeps_full_explanation_promise_text(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        diagnostics = hala_circuit_validate_frozen_bundle(bundle)

        self.assertEqual(
            bundle.explanation.public_promises[1],
            "formal topology table feeds solver preparation and scheduler reuse",
        )
        self.assertNotIn(
            "formal topology table feeds solver preparation and scheduler re",
            bundle.explanation.public_promises,
        )
        self.assertEqual(
            tuple(diagnostic.code for diagnostic in diagnostics),
            (),
        )

    def test_frozen_schematic_rejects_generic_only_primary_parameters(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("teaching_voltage_divider")
        first_component = bundle.schematic.components[0]
        drifted_component = HalaCircuitFrozenComponent(
            identifier=first_component.identifier,
            kind=first_component.kind,
            model=first_component.model,
            nodes=first_component.nodes,
            parameters={"value": first_component.parameters["resistance"]},
            notes=first_component.notes,
        )
        drifted_components = (drifted_component,) + bundle.schematic.components[1:]
        drifted_bundle = replace(
            bundle,
            schematic=replace(bundle.schematic, components=drifted_components),
        )

        diagnostics = hala_circuit_validate_frozen_bundle(drifted_bundle)

        self.assertIn(
            "HALA_CIRCUIT_PARAMETER_PRIMARY_KEY_MISSING",
            tuple(diagnostic.code for diagnostic in diagnostics),
        )

    def test_formal_asset_document_read_and_write_helpers_round_trip_selected_assets(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")
        sample_name = "device_library_rc_filter_repro"
        sample_path = hala_circuit_regression_sample_asset_path(sample_name)

        with tempfile.TemporaryDirectory() as temp_dir:
            written_workspace = hala_circuit_write_formal_asset_document(
                temp_dir,
                bundle,
                HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                regression_sample_name=sample_name,
            )
            written_sample = hala_circuit_write_formal_asset_document(
                temp_dir,
                bundle,
                sample_path,
                regression_sample_name=sample_name,
            )
            workspace_payload = json.loads(
                hala_circuit_formal_asset_document_read(
                    temp_dir,
                    HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                    regression_sample_name=sample_name,
                )
            )
            sample_payload = json.loads(
                hala_circuit_formal_asset_document_read(
                    temp_dir,
                    sample_path,
                    regression_sample_name=sample_name,
                )
            )

        self.assertEqual(
            written_workspace.name,
            "schematic_modeling_workspace_entry.json",
        )
        self.assertEqual(written_sample.name, f"{sample_name}.json")
        self.assertEqual(
            workspace_payload,
            hala_circuit_formal_asset_document(
                bundle,
                HALA_CIRCUIT_WORKSPACE_ENTRY_ASSET,
                regression_sample_name=sample_name,
            ),
        )
        self.assertEqual(
            sample_payload,
            hala_circuit_formal_asset_document(
                bundle,
                sample_path,
                regression_sample_name=sample_name,
            ),
        )

        with tempfile.TemporaryDirectory() as temp_dir:
            with self.assertRaisesRegex(
                KeyError,
                "unknown circuit formal asset document",
            ):
                hala_circuit_formal_asset_document_read(
                    temp_dir,
                    "rsrc/hala-circuit/missing.json",
                    regression_sample_name=sample_name,
                )
            with self.assertRaisesRegex(
                KeyError,
                "unknown circuit formal asset document",
            ):
                hala_circuit_write_formal_asset_document(
                    temp_dir,
                    bundle,
                    "rsrc/hala-circuit/missing.json",
                    regression_sample_name=sample_name,
                )

    def test_formal_asset_documents_json_helpers_preserve_aggregate_export_surface(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")
        sample_name = "device_library_rc_filter_repro"
        rendered = hala_circuit_formal_asset_documents_format_json(
            bundle,
            regression_sample_name=sample_name,
        )

        self.assertEqual(
            json.loads(rendered),
            hala_circuit_formal_asset_documents(
                bundle,
                regression_sample_name=sample_name,
            ),
        )

        with tempfile.TemporaryDirectory() as temp_dir:
            output_path = Path(temp_dir) / "docs" / "formal_asset_documents.json"
            written_path = hala_circuit_write_formal_asset_documents_json_document(
                output_path,
                bundle,
                regression_sample_name=sample_name,
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                rendered,
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_circuit_formal_asset_documents(
                    bundle,
                    regression_sample_name=sample_name,
                ),
            )

    def test_formal_asset_documents_json_bundle_loader_round_trips_rendered_payload(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        rendered = hala_circuit_formal_asset_documents_format_json(bundle)

        rebuilt = hala_circuit_bundle_from_formal_asset_documents_json(rendered)

        self.assertEqual(rebuilt.to_dict(), bundle.to_dict())

    def test_formal_asset_documents_json_bundle_loader_rejects_non_mapping_payload(
        self,
    ) -> None:
        with self.assertRaisesRegex(ValueError, "must decode to an object mapping"):
            hala_circuit_bundle_from_formal_asset_documents_json("[]")

    def test_formal_asset_documents_json_document_loader_round_trips_written_document(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")
        sample_name = "device_library_rc_filter_repro_variant"

        with tempfile.TemporaryDirectory() as temp_dir:
            output_path = Path(temp_dir) / "docs" / "formal_asset_documents.json"
            hala_circuit_write_formal_asset_documents_json_document(
                output_path,
                bundle,
                regression_sample_name=sample_name,
            )

            loaded = hala_circuit_load_formal_asset_bundle_json_document(output_path)

        self.assertEqual(loaded.to_dict(), bundle.to_dict())

    def test_export_sample_formal_asset_documents_json_helpers_use_public_sample_stem(
        self,
    ) -> None:
        sample_name = "solver_condition_lc_startup"
        bundle = hala_circuit_load_builtin_bundle(sample_name)
        sample_path = hala_circuit_regression_sample_asset_path(sample_name)
        legacy_path = hala_circuit_regression_sample_asset_path(
            bundle.schematic.object_id
        )
        rendered = hala_circuit_export_sample_formal_asset_documents_format_json(
            sample_name
        )

        self.assertEqual(
            json.loads(rendered),
            hala_circuit_formal_asset_documents(bundle),
        )
        self.assertIn(sample_path, json.loads(rendered))
        self.assertNotIn(legacy_path, json.loads(rendered))

        with tempfile.TemporaryDirectory() as temp_dir:
            output_path = Path(temp_dir) / "docs" / "sample_formal_asset_documents.json"
            written_path = hala_circuit_export_sample_formal_asset_documents_json_document(
                output_path,
                sample_name,
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                rendered,
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                hala_circuit_formal_asset_documents(bundle),
            )

    def test_formal_asset_sync_report_helpers_preserve_text_summary(self) -> None:
        bundle = hala_circuit_load_builtin_bundle("solver_condition_lc_startup")
        sample_name = "solver_condition_lc_startup"

        with tempfile.TemporaryDirectory() as temp_dir:
            root_path = Path(temp_dir)
            hala_circuit_write_formal_asset_documents(
                temp_dir,
                bundle,
                regression_sample_name=sample_name,
            )
            sync_report = hala_circuit_verify_formal_asset_documents(
                temp_dir,
                bundle,
                regression_sample_name=sample_name,
            )
            rendered = hala_circuit_formal_asset_sync_report_format(sync_report)

            self.assertEqual(
                rendered,
                hala_circuit_formal_asset_sync_report_format(
                    root=temp_dir,
                    bundle=bundle,
                    regression_sample_name=sample_name,
                ),
            )
            self.assertIn(f"RootPath: {sync_report.root_path}", rendered)
            self.assertIn(f"CheckedAssets: {sync_report.checked_assets}", rendered)
            self.assertIn(
                f"InSync: {'yes' if sync_report.in_sync else 'no'}",
                rendered,
            )
            self.assertIn(
                f"AssetStatus[0]: {HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET}",
                rendered,
            )

            output_path = root_path / "docs" / "formal_asset_sync.txt"
            written_path = hala_circuit_write_formal_asset_sync_report_document(
                output_path,
                root=temp_dir,
                bundle=bundle,
                regression_sample_name=sample_name,
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                hala_circuit_formal_asset_sync_report_format(sync_report),
            )

    def test_formal_asset_sync_report_json_helpers_preserve_structured_payload(
        self,
    ) -> None:
        bundle = hala_circuit_load_builtin_bundle("device_library_rc_filter_repro")
        sample_name = "device_library_rc_filter_repro"

        with tempfile.TemporaryDirectory() as temp_dir:
            root_path = Path(temp_dir)
            hala_circuit_write_formal_asset_documents(
                temp_dir,
                bundle,
                regression_sample_name=sample_name,
            )
            sync_report = hala_circuit_verify_formal_asset_documents(
                temp_dir,
                bundle,
                regression_sample_name=sample_name,
            )
            rendered = hala_circuit_formal_asset_sync_report_format_json(
                sync_report
            )

            self.assertEqual(
                rendered,
                hala_circuit_formal_asset_sync_report_format_json(
                    root=temp_dir,
                    bundle=bundle,
                    regression_sample_name=sample_name,
                ),
            )
            self.assertEqual(json.loads(rendered), sync_report.to_dict())
            self.assertEqual(
                json.loads(rendered)["asset_statuses"][0]["asset_path"],
                HALA_CIRCUIT_SCHEMATIC_OBJECT_ASSET,
            )

            output_path = root_path / "docs" / "formal_asset_sync.json"
            written_path = (
                hala_circuit_write_formal_asset_sync_report_json_document(
                    output_path,
                    root=temp_dir,
                    bundle=bundle,
                    regression_sample_name=sample_name,
                )
            )

            self.assertEqual(written_path, output_path)
            self.assertEqual(
                written_path.read_text(encoding="utf-8"),
                hala_circuit_formal_asset_sync_report_format_json(sync_report),
            )
            self.assertEqual(
                json.loads(written_path.read_text(encoding="utf-8")),
                sync_report.to_dict(),
            )


if __name__ == "__main__":
    unittest.main()
