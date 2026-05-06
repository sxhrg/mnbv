import json
from dataclasses import replace
from enum import Enum

import pytest

from hala.notebook import (
    hala_notebook_archive_workspace,
    hala_notebook_asset_manifest,
    hala_notebook_foundation_bundle,
    hala_notebook_foundation_freeze_readiness_report,
    hala_notebook_load_typed_formal_asset,
    hala_notebook_register_workspace_entry_routes,
    hala_notebook_shell_workspace_bridge,
    hala_notebook_shell_workspace_bridges,
    hala_notebook_teaching_sample_pack,
    hala_notebook_validate_archived_workspace,
    hala_notebook_validate_foundation_bundle,
    hala_notebook_validate_foundation_freeze_readiness_report,
    hala_notebook_validate_sample_pack,
    hala_notebook_validate_shell_workspace_bridge,
    hala_notebook_validate_workspace_bundle,
    hala_notebook_validate_workspace_entry,
    hala_notebook_workspace_entry,
    hala_notebook_workspace_bundle,
    hala_notebook_workspace_route_catalog,
    hala_notebook_workspace_route_catalog_from_mapping,
    hala_notebook_workspace_route_catalog_json,
    to_markdown,
)


def _diagnostic_codes(report):
    return {diag.code for diag in report.diagnostics}


def _compact_json(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def test_validate_shell_workspace_bridge_accepts_bridge_object():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")

    report = hala_notebook_validate_shell_workspace_bridge(bridge)

    assert bridge.asset_path == "shell_workspace_bridges/notebook-kernel-teaching-sample"
    assert report.valid is True
    assert "HALA_NOTEBOOK_SHELL_BRIDGE_VALIDATED" in _diagnostic_codes(report)


def test_validate_shell_workspace_bridge_accepts_bridge_collection_output():
    reports = tuple(
        hala_notebook_validate_shell_workspace_bridge(bridge)
        for bridge in hala_notebook_shell_workspace_bridges()
    )

    assert len(reports) == 3
    assert all(report.valid for report in reports)


def test_validate_shell_workspace_bridge_rejects_ambiguous_bridge_arguments():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")

    with pytest.raises(TypeError, match="bridge must be omitted"):
        hala_notebook_validate_shell_workspace_bridge(bridge, bridge=bridge)


def test_validate_shell_workspace_bridge_rejects_top_level_contract_drift():
    bridge = replace(
        hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample"),
        packet="P1-NOTEBOOK-SHELL-BRIDGE-DRIFT",
        schema_version=7,
        version_tag="hala.notebook.foundation.drift",
    )

    report = hala_notebook_validate_shell_workspace_bridge(bridge)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SHELL_BRIDGE_PACKET_INVALID",
        "HALA_NOTEBOOK_SHELL_BRIDGE_SCHEMA_MISMATCH",
        "HALA_NOTEBOOK_SHELL_BRIDGE_VERSION_TAG_MISMATCH",
    }


def test_shell_workspace_bridge_exposes_typed_notebook_binding_and_recovery_state():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")

    notebook_binding = bridge.workspace_session_payload["notebook_binding"]
    notebook_focus = bridge.active_context_payload["notebook_focus"]
    notebook_recovery_state = bridge.crash_recovery_snapshot_payload["notebook_recovery_state"]

    assert notebook_binding["session_id"] == "notebook-teaching-session"
    assert notebook_binding["workspace_result_asset_path"] == "workspace_session_result_object_pack"
    assert notebook_focus["notebook_document_id"] == bridge.active_context_payload["active_document_id"]
    assert notebook_focus["result_panel_id"] == bridge.layout_payload["floating_panels"][0]["panel_id"]
    assert notebook_recovery_state["record_id"] == "notebook-teaching-session-recovery"
    assert notebook_recovery_state["clean_shutdown"] is False
    assert bridge.crash_recovery_snapshot_payload["open_documents"][0]["document_role"] == "notebook_session"


def test_validate_shell_workspace_bridge_rejects_missing_typed_notebook_contracts():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")
    workspace_payload = dict(bridge.workspace_session_payload)
    recovery_payload = dict(bridge.crash_recovery_snapshot_payload)
    workspace_payload.pop("notebook_binding", None)
    recovery_payload.pop("notebook_recovery_state", None)
    drifted_bridge = replace(
        bridge,
        workspace_session_payload=workspace_payload,
        crash_recovery_snapshot_payload=recovery_payload,
        workspace_session_json=_compact_json(workspace_payload),
        crash_recovery_snapshot_json=_compact_json(recovery_payload),
    )

    report = hala_notebook_validate_shell_workspace_bridge(drifted_bridge)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_BINDING_MISSING",
        "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_STATE_MISSING",
    }


def test_validate_shell_workspace_bridge_rejects_missing_notebook_focus():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")
    active_context_payload = dict(bridge.active_context_payload)
    active_context_payload.pop("notebook_focus", None)
    drifted_bridge = replace(
        bridge,
        active_context_payload=active_context_payload,
        active_context_json=_compact_json(active_context_payload),
    )

    report = hala_notebook_validate_shell_workspace_bridge(drifted_bridge)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_FOCUS_MISSING",
    }


def test_register_workspace_entry_routes_accepts_object_registrar():
    class Registrar:
        def __init__(self):
            self.calls = []

        def register_route(self, *args):
            self.calls.append(args)
            return 0

    registrar = Registrar()

    catalog = hala_notebook_register_workspace_entry_routes(registrar)

    assert len(registrar.calls) == len(catalog.registry_bindings)
    assert registrar.calls[0][0] == catalog.registry_bindings[0].route_id
    assert registrar.calls[0][1] == catalog.registry_bindings[0].entry_id
    assert registrar.calls[0][2] == catalog.registry_bindings[0].surface_name


def test_register_workspace_entry_routes_rejects_failed_object_registrar_status():
    class Registrar:
        def __init__(self):
            self.calls = []

        def register_route(self, *args):
            self.calls.append(args)
            return 3 if len(self.calls) == 2 else 0

    registrar = Registrar()

    with pytest.raises(RuntimeError) as exc_info:
        hala_notebook_register_workspace_entry_routes(registrar)

    assert "failed to register notebook workspace route" in str(exc_info.value)
    assert registrar.calls[1][0] in str(exc_info.value)


def test_register_workspace_entry_routes_rejects_failed_callable_registrar():
    calls = []

    def registrar(binding):
        calls.append(binding)
        return False if binding["surface_name"] == "task_scheduler" else True

    with pytest.raises(RuntimeError) as exc_info:
        hala_notebook_register_workspace_entry_routes(registrar)

    assert "failed to register notebook workspace route" in str(exc_info.value)
    assert "task_scheduler" in str(exc_info.value)


def test_register_workspace_entry_routes_accepts_bound_register_route_callable():
    class RegistrarStatus(Enum):
        OK = 0

    class Registrar:
        def __init__(self):
            self.calls = []

        def register_route(
            self,
            route_id,
            entry_id,
            surface_name,
            logical_asset,
            object_type,
            version_tag,
            public_surface=True,
        ):
            self.calls.append(
                {
                    "route_id": route_id,
                    "entry_id": entry_id,
                    "surface_name": surface_name,
                    "logical_asset": logical_asset,
                    "object_type": object_type,
                    "version_tag": version_tag,
                    "public_surface": public_surface,
                }
            )
            return RegistrarStatus.OK

    registrar = Registrar()

    catalog = hala_notebook_register_workspace_entry_routes(registrar.register_route)

    assert len(registrar.calls) == len(catalog.registry_bindings)
    assert registrar.calls[0]["route_id"] == catalog.registry_bindings[0].route_id
    assert registrar.calls[0]["surface_name"] == catalog.registry_bindings[0].surface_name
    assert registrar.calls[0]["public_surface"] is catalog.registry_bindings[0].public_surface


def test_register_workspace_entry_routes_accepts_keyword_callable_with_full_binding_payload():
    calls = []

    def registrar(**binding):
        calls.append(binding)
        return {"status": {"name": "ok"}}

    catalog = hala_notebook_register_workspace_entry_routes(registrar)

    assert len(calls) == len(catalog.registry_bindings)
    assert calls[0]["route_id"] == catalog.registry_bindings[0].route_id
    assert calls[0]["canonical_surface"] == catalog.registry_bindings[0].canonical_surface
    assert calls[0]["frozen_entry_id"] == catalog.registry_bindings[0].frozen_entry_id


def test_register_workspace_entry_routes_rejects_failed_keyword_callable_mapping_status():
    def registrar(**binding):
        if binding["surface_name"] == "task_scheduler":
            return {"status": {"value": 3}}
        return {"ok": True}

    with pytest.raises(RuntimeError) as exc_info:
        hala_notebook_register_workspace_entry_routes(registrar)

    assert "failed to register notebook workspace route" in str(exc_info.value)
    assert "task_scheduler" in str(exc_info.value)


def test_workspace_route_catalog_round_trips_registry_binding_full_payload():
    catalog = hala_notebook_workspace_route_catalog()
    payload = json.loads(hala_notebook_workspace_route_catalog_json(catalog))
    restored = hala_notebook_workspace_route_catalog_from_mapping(payload)

    assert payload["registry_bindings"][0]["canonical_surface"] == catalog.registry_bindings[0].canonical_surface
    assert payload["registry_bindings"][0]["frozen_entry_id"] == catalog.registry_bindings[0].frozen_entry_id
    assert restored.registry_bindings == catalog.registry_bindings


def test_asset_manifest_exposes_workspace_entry_logical_aliases():
    manifest = hala_notebook_asset_manifest()

    assert manifest["desktop_shell.workspace/notebook_workspace_entry"] == (
        "workspace_entry/notebook_workspace_entry.json"
    )
    assert manifest["desktop_shell.workspace/notebook_workspace_routes"] == (
        "workspace_entry/notebook_workspace_routes.json"
    )


def test_typed_loader_accepts_workspace_entry_logical_aliases():
    assert hala_notebook_load_typed_formal_asset(
        "desktop_shell.workspace/notebook_workspace_entry"
    ) == hala_notebook_workspace_entry()
    assert hala_notebook_load_typed_formal_asset(
        "desktop_shell.workspace/notebook_workspace_routes"
    ) == hala_notebook_workspace_route_catalog()


def test_validate_workspace_entry_accepts_frozen_assets():
    report = hala_notebook_validate_workspace_entry(hala_notebook_workspace_entry())

    assert report.valid is True
    assert report.validation_id == "workspace_entry.interactive_notebook_kernel"
    assert "HALA_NOTEBOOK_WORKSPACE_ENTRY_VALIDATED" in _diagnostic_codes(report)


def test_validate_workspace_entry_rejects_top_level_contract_drift():
    workspace_entry = replace(
        hala_notebook_workspace_entry(),
        packet="P1-NOTEBOOK-WORKSPACE-DRIFT",
        schema_version=7,
        version_tag="hala.notebook.foundation.drift",
    )

    report = hala_notebook_validate_workspace_entry(workspace_entry)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_WORKSPACE_ENTRY_PACKET_INVALID",
        "HALA_NOTEBOOK_WORKSPACE_ENTRY_SCHEMA_MISMATCH",
        "HALA_NOTEBOOK_WORKSPACE_ENTRY_VERSION_TAG_MISMATCH",
    }


def test_validate_sample_pack_rejects_private_runtime_error_model_semantics():
    sample = hala_notebook_teaching_sample_pack()
    drifted_trace = replace(
        sample.workspace_result_pack.execution_traces[0],
        runtime_status="NOTEBOOK_OK",
        error_domain="NOTEBOOK_DOMAIN",
    )
    drifted_snapshot = replace(
        sample.workspace_result_pack.variable_snapshots[0],
        runtime_status="HALA_NOTEBOOK_READY",
    )
    drifted_recovery = replace(
        sample.recovery_cache_pack.recovery_record,
        runtime_status="NOTEBOOK_RECOVERED",
        error_domain="HALA_DOMAIN_NOTEBOOK",
    )
    drifted_workspace_pack = replace(
        sample.workspace_result_pack,
        execution_traces=(drifted_trace, *sample.workspace_result_pack.execution_traces[1:]),
        variable_snapshots=(drifted_snapshot, *sample.workspace_result_pack.variable_snapshots[1:]),
    )
    drifted_recovery_pack = replace(
        sample.recovery_cache_pack,
        execution_traces=(drifted_trace, *sample.recovery_cache_pack.execution_traces[1:]),
        variable_snapshots=(drifted_snapshot, *sample.recovery_cache_pack.variable_snapshots[1:]),
        recovery_record=drifted_recovery,
    )
    drifted_sample = replace(
        sample,
        workspace_result_pack=drifted_workspace_pack,
        recovery_cache_pack=drifted_recovery_pack,
    )

    report = hala_notebook_validate_sample_pack(drifted_sample)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SAMPLE_RUNTIME_STATUS_INVALID",
        "HALA_NOTEBOOK_SAMPLE_ERROR_DOMAIN_INVALID",
    }


def test_validate_sample_pack_rejects_asset_pack_contract_drift():
    sample = hala_notebook_teaching_sample_pack()
    drifted_workspace_pack = replace(
        sample.workspace_result_pack,
        schema_version=7,
        scheduler_entry="private_notebook_scheduler",
    )
    drifted_recovery_record = replace(
        sample.recovery_cache_pack.recovery_record,
        cache_asset_path="private_notebook_cache",
    )
    drifted_recovery_pack = replace(
        sample.recovery_cache_pack,
        version_tag="hala.notebook.private_cache",
        project_entry="private_notebook_project",
        recovery_record=drifted_recovery_record,
    )
    drifted_sample = replace(
        sample,
        workspace_result_pack=drifted_workspace_pack,
        recovery_cache_pack=drifted_recovery_pack,
    )

    report = hala_notebook_validate_sample_pack(drifted_sample)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SAMPLE_PACK_SCHEMA_MISMATCH",
        "HALA_NOTEBOOK_SAMPLE_PACK_VERSION_TAG_MISMATCH",
        "HALA_NOTEBOOK_SAMPLE_PACK_ROUTE_MISMATCH",
        "HALA_NOTEBOOK_SAMPLE_RECOVERY_CACHE_ASSET_MISMATCH",
    }


def test_validate_workspace_bundle_accepts_frozen_assets():
    report = hala_notebook_validate_workspace_bundle("notebook-kernel-teaching-sample")

    assert report.valid is True
    assert report.validation_id == "workspace_bundle.notebook-kernel-teaching-sample"
    assert "HALA_NOTEBOOK_WORKSPACE_BUNDLE_VALIDATED" in _diagnostic_codes(report)


def test_validate_workspace_bundle_rejects_route_catalog_drift():
    bundle = hala_notebook_workspace_bundle("notebook-kernel-teaching-sample")
    drifted_bundle = replace(
        bundle,
        workspace_route_catalog=replace(bundle.workspace_route_catalog, route_count=0),
    )

    report = hala_notebook_validate_workspace_bundle(drifted_bundle)

    assert report.valid is False
    assert any(
        diag.code == "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SHARED_VIEW_MISMATCH"
        and (diag.context or {}).get("field_name") == "workspace_route_catalog"
        for diag in report.diagnostics
    )


def test_validate_workspace_bundle_rejects_shared_foundation_and_acceptance_drift():
    bundle = hala_notebook_workspace_bundle("notebook-kernel-teaching-sample")
    drifted_bundle = replace(
        bundle,
        workflow_contracts=(),
        sample_acceptance=replace(bundle.sample_acceptance, passed=False),
        workspace_bundle=replace(bundle.workspace_bundle, scenario="Drifted teaching sample"),
    )

    report = hala_notebook_validate_workspace_bundle(drifted_bundle)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SHARED_VIEW_MISMATCH",
        "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_PACK_MISMATCH",
        "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SAMPLE_ACCEPTANCE_MISMATCH",
    }


def test_validate_workspace_bundle_rejects_shell_bridge_typed_contract_drift():
    bundle = hala_notebook_workspace_bundle("notebook-kernel-teaching-sample")
    bridge = bundle.shell_workspace_bridge
    active_context_payload = dict(bridge.active_context_payload)
    active_context_payload.pop("notebook_focus", None)
    drifted_bridge = replace(
        bridge,
        active_context_payload=active_context_payload,
        active_context_json=_compact_json(active_context_payload),
    )
    drifted_bundle = replace(bundle, shell_workspace_bridge=drifted_bridge)

    report = hala_notebook_validate_workspace_bundle(drifted_bundle)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_FOCUS_MISSING",
        "HALA_NOTEBOOK_WORKSPACE_BUNDLE_SHELL_BRIDGE_MISMATCH",
    }


def test_workspace_bundle_markdown_exports_shell_bridge_typed_contracts():
    bundle = hala_notebook_workspace_bundle("notebook-kernel-teaching-sample")

    rendered = to_markdown(bundle)

    assert "Shell Workspace Bridge" in rendered
    assert "Notebook Binding" in rendered
    assert "Notebook Focus" in rendered
    assert "Notebook Recovery State" in rendered
    assert "notebook-teaching-session-recovery" in rendered


def test_validate_foundation_bundle_accepts_frozen_assets():
    report = hala_notebook_validate_foundation_bundle(hala_notebook_foundation_bundle())

    assert report.valid is True
    assert report.validation_id == "foundation_bundle.interactive_notebook_kernel"
    assert "HALA_NOTEBOOK_FOUNDATION_BUNDLE_VALIDATED" in _diagnostic_codes(report)


def test_validate_foundation_freeze_readiness_report_accepts_frozen_asset():
    report = hala_notebook_validate_foundation_freeze_readiness_report(
        hala_notebook_foundation_freeze_readiness_report()
    )

    assert report.valid is True
    assert report.validation_id == "foundation_freeze_readiness_report.interactive_notebook_kernel"
    assert "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_VALIDATED" in _diagnostic_codes(report)


def test_validate_foundation_freeze_readiness_report_rejects_contract_and_state_drift():
    readiness = hala_notebook_foundation_freeze_readiness_report()
    drifted_readiness = replace(
        readiness,
        report_id="foundation_freeze_readiness_report.drift",
        packet="P1-NOTEBOOK-FOUNDATION-DRIFT",
        asset_path="foundation_freeze_readiness_report.drift",
        foundation_ready=not readiness.foundation_ready,
        public_capabilities=("formal_notebook_session_object",),
        ipynb_import_export_bridge_exit_condition="drifted_exit_condition",
        reference_threshold_semantics={"jupyterlab_workflow_reference": "drifted"},
    )

    report = hala_notebook_validate_foundation_freeze_readiness_report(drifted_readiness)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ID_INVALID",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PACKET_INVALID",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ASSET_PATH_INVALID",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FOUNDATION_READY_MISMATCH",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PUBLIC_CAPABILITY_MISMATCH",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_IPYNB_EXIT_CONDITION_MISMATCH",
        "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_REFERENCE_THRESHOLD_MISMATCH",
    }


def test_validate_foundation_bundle_rejects_top_level_contract_and_stage_deliverable_drift():
    foundation_bundle = hala_notebook_foundation_bundle()
    drifted_stage_deliverables = tuple(
        replace(deliverable, asset_path="shell_workspace_bridges_missing")
        if deliverable.category == "integration"
        else deliverable
        for deliverable in foundation_bundle.stage_deliverables
        if deliverable.category != "template"
    )
    foundation_bundle = replace(
        foundation_bundle,
        packet="P1-NOTEBOOK-BUNDLE-DRIFT",
        schema_version=7,
        version_tag="hala.notebook.foundation.drift",
        stage_deliverables=drifted_stage_deliverables,
    )

    report = hala_notebook_validate_foundation_bundle(foundation_bundle)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET_INVALID",
        "HALA_NOTEBOOK_FOUNDATION_BUNDLE_SCHEMA_MISMATCH",
        "HALA_NOTEBOOK_FOUNDATION_BUNDLE_VERSION_TAG_MISMATCH",
        "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_CATEGORY_MISSING",
        "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_ASSET_UNRESOLVED",
    }


def test_validate_archived_workspace_passes_for_frozen_archive(tmp_path):
    archive_root = tmp_path / "archive"
    hala_notebook_archive_workspace(archive_root)

    report = hala_notebook_validate_archived_workspace(archive_root)

    assert report.valid is True
    assert report.validation_id == "archived_workspace.interactive_notebook_kernel"
    assert "HALA_NOTEBOOK_ARCHIVE_VALIDATED" in _diagnostic_codes(report)


def test_validate_archived_workspace_detects_manifest_and_asset_drift(tmp_path):
    archive_root = tmp_path / "archive"
    hala_notebook_archive_workspace(archive_root)

    manifest_path = archive_root / "asset_manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["foundation_bundle"] = "foundation_bundle.drift.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")

    foundation_bundle_path = archive_root / "foundation_bundle.json"
    foundation_bundle = json.loads(foundation_bundle_path.read_text(encoding="utf-8"))
    foundation_bundle["packet"] = "P1-NOTEBOOK-BUNDLE-DRIFT"
    foundation_bundle_path.write_text(
        json.dumps(foundation_bundle, indent=2),
        encoding="utf-8",
    )

    report = hala_notebook_validate_archived_workspace(archive_root)

    assert report.valid is False
    assert _diagnostic_codes(report) >= {
        "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISMATCH",
        "HALA_NOTEBOOK_ARCHIVE_ASSET_CONTENT_MISMATCH",
    }
