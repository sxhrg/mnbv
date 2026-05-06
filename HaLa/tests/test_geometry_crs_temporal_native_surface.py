from types import SimpleNamespace

import hala.geometry.crs_foundation as crs


_TEMPORAL_CONTRACT_CACHE_CLEARERS = (
    crs.crs_temporal_reference_contract_records.cache_clear,
    crs._native_temporal_reference_contract_records.cache_clear,
    crs._native_temporal_reference_contract_record_lookup.cache_clear,
    crs._native_temporal_reference_contract_record_for_owner.cache_clear,
    crs._native_temporal_reference_contract_records_for_workflow.cache_clear,
)


def _clear_temporal_contract_caches() -> None:
    for clear in _TEMPORAL_CONTRACT_CACHE_CLEARERS:
        clear()


def _contract(
    *,
    contract_id: str,
    owner_kind: str,
    owner_id: str,
    workflow_id: str,
) -> crs.CrsTemporalReferenceContract:
    return crs.CrsTemporalReferenceContract(
        contract_id=contract_id,
        contract_kind="remote_task_sheet_temporal_trace",
        owner_kind=owner_kind,
        owner_id=owner_id,
        workflow_id=workflow_id,
        scenario="Deterministic regression",
        source_crs_id="EPSG:4326",
        target_crs_id="EPSG:4490",
        source_temporal_frame_id="WGS84_ensemble_dynamic",
        target_temporal_frame_id="CGCS2000_epoch_2000.0",
        source_reference_epoch=2026.205,
        target_reference_epoch=2000.0,
        temporal_reference_policy="source_observation_epoch_to_target_reference_epoch",
        linked_template_id="urban_road_network_navigation",
        linked_dem_cache_id="dem_cache_urban_navigation",
        evidence_asset="remote_sensing_assets/task_sheets/native-contract",
        compare_anchor="EPSG:4490",
        archive_scope="Remote sensing preprocessing and thematic interpretation",
        trace_anchor="remote_sensing_assets/task_sheets/native-contract",
        integration_targets=("desktop_shell.workspace", "task_scheduler", "project_space"),
        alignment_status="aligned_with_registry_and_template",
    )


def test_crs_temporal_reference_contract_public_surface_prefers_native(monkeypatch):
    _clear_temporal_contract_caches()
    try:
        records_contract = _contract(
            contract_id="native:list",
            owner_kind="survey_area_template",
            owner_id="template-native",
            workflow_id="workflow:list",
        )
        lookup_contract = _contract(
            contract_id="native:lookup",
            owner_kind="remote_sensing_task_sheet",
            owner_id="task-lookup",
            workflow_id="workflow:lookup",
        )
        owner_contract = _contract(
            contract_id="native:owner",
            owner_kind="survey_area_template",
            owner_id="template-owner",
            workflow_id="workflow:owner",
        )
        workflow_contract = _contract(
            contract_id="native:workflow",
            owner_kind="remote_sensing_task_sheet",
            owner_id="task-workflow",
            workflow_id="workflow:native",
        )

        def _boom(*_args, **_kwargs):
            raise AssertionError("python temporal-contract fallback should not run")

        monkeypatch.setattr(
            crs,
            "_native_temporal_reference_contract_records",
            lambda: (records_contract,),
        )
        monkeypatch.setattr(
            crs,
            "_native_temporal_reference_contract_record_lookup",
            lambda contract_id: lookup_contract if contract_id == "native:lookup" else None,
        )
        monkeypatch.setattr(
            crs,
            "_native_temporal_reference_contract_record_for_owner",
            lambda owner_kind, owner_id: (
                owner_contract
                if (owner_kind, owner_id) == ("survey_area_template", "template-owner")
                else None
            ),
        )
        monkeypatch.setattr(
            crs,
            "_native_temporal_reference_contract_records_for_workflow",
            lambda workflow_id: (workflow_contract,) if workflow_id == "workflow:native" else (),
        )
        monkeypatch.setattr(crs, "crs_temporal_reference_contracts", _boom)

        assert crs.crs_temporal_reference_contract_records() == (records_contract,)

        monkeypatch.setattr(crs, "crs_temporal_reference_contract_records", _boom)

        assert crs.crs_temporal_reference_contract_record_lookup("native:lookup") == lookup_contract
        assert (
            crs.crs_temporal_reference_contract_record_for_owner(
                "survey_area_template",
                "template-owner",
            )
            == owner_contract
        )
        assert crs.crs_temporal_reference_contract_records_for_workflow("workflow:native") == (
            workflow_contract,
        )
    finally:
        _clear_temporal_contract_caches()


def test_crs_temporal_reference_contract_probe_reports_fast_path_exports(monkeypatch):
    fast_path_ops = (
        "crs_temporal_reference_contract_records",
        "crs_temporal_reference_contract_record_lookup",
        "crs_temporal_reference_contract_record_for_owner",
        "crs_temporal_reference_contract_records_for_workflow",
    )
    fake_lib = SimpleNamespace(
        hala_gis_crs_temporal_reference_contract_count=object(),
        hala_gis_crs_temporal_reference_contract_get=object(),
        hala_gis_crs_temporal_reference_contract_lookup=object(),
        hala_gis_crs_temporal_reference_contract_lookup_for_owner=object(),
        hala_gis_crs_temporal_reference_contract_count_for_workflow=object(),
        hala_gis_crs_temporal_reference_contract_get_for_workflow=object(),
    )

    monkeypatch.setattr(crs, "_load_native_crs_lib", lambda: fake_lib)

    probe = crs.crs_fast_path_probe()
    packet = crs.crs_surface_packet()
    report = crs.crs_backend_report()

    assert set(fast_path_ops).issubset(packet.operations)
    assert set(fast_path_ops).issubset(report["accelerated_operations"])
    for operation in fast_path_ops:
        assert probe[operation] is True
        assert report["fast_path_probe"][operation] is True
