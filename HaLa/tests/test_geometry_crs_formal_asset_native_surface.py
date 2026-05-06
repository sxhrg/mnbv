from types import SimpleNamespace

import hala.geometry as geometry
import hala.geometry.crs_foundation as crs


_FORMAL_ASSET_CACHE_CLEARERS = (
    crs.crs_registry_entry_records.cache_clear,
    crs.crs_survey_area_template_records.cache_clear,
    crs.crs_dem_layer_cache_records.cache_clear,
    crs.crs_remote_sensing_task_sheet_records.cache_clear,
    crs._native_crs_registry_entry_records.cache_clear,
    crs._native_crs_registry_entry_record_lookup.cache_clear,
    crs._native_crs_survey_area_template_records.cache_clear,
    crs._native_crs_survey_area_template_record_lookup.cache_clear,
    crs._native_crs_dem_layer_cache_records.cache_clear,
    crs._native_crs_dem_layer_cache_record_lookup.cache_clear,
    crs._native_crs_remote_sensing_task_sheet_records.cache_clear,
    crs._native_crs_remote_sensing_task_sheet_record_lookup.cache_clear,
)


def _clear_formal_asset_caches() -> None:
    for clear in _FORMAL_ASSET_CACHE_CLEARERS:
        clear()


def _registry_entry(crs_id: str) -> crs.CrsRegistryEntry:
    return crs.CrsRegistryEntry(
        crs_id=crs_id,
        display_name="Native registry entry",
        authority="EPSG",
        datum_id="WGS84",
        coordinate_kind="geodetic",
        coordinate_system="ellipsoidal_lat_lon",
        projection_pipeline="geodetic_identity;ellipsoid_forward_inverse",
        unit_name="degree",
        area_of_use="Deterministic regression",
        temporal_frame_id="WGS84_ensemble_dynamic",
        vertical_reference_id="EGM96",
        asset_path="coordinate_reference_assets/crs_registry/native-registry-entry",
        comparison_group="native-regression",
        srid=4326,
        axis_count=2,
        commitment=crs.CrsCommitment.PUBLIC_MAINLINE,
        reference_epoch=1984.0,
        measurement_accuracy_m=1.5,
        supports_geodesic_mainline=True,
        supports_seven_parameter_chain=True,
        supports_grid_correction_chain=False,
        supports_projection_pipeline_eval=True,
    )


def _survey_area_template(template_id: str) -> crs.CrsSurveyAreaTemplate:
    return crs.CrsSurveyAreaTemplate(
        template_id=template_id,
        display_name="Native template",
        scenario="Deterministic regression",
        workflow_id="workflow:native-template",
        default_horizontal_crs_id="EPSG:4490",
        default_vertical_reference_id="CN2000_HEIGHT",
        default_temporal_frame_id="CGCS2000_epoch_2000.0",
        temporal_reference_policy="source_observation_epoch_to_target_reference_epoch",
        asset_path="survey_preparation_assets/templates/native-template",
        integration_targets=("desktop_shell.workspace", "project_space"),
        input_formats=("GeoJSON", "GeoPackage"),
        output_formats=("GeoPackage", "workspace_archive"),
        dem_cache_id="dem_cache_native",
        guidance_note="Keep native-first formal assets deterministic.",
        boundary_version_declaration="GeoPackage=OGC_1.3",
        boundary_unit_declaration="horizontal=metre;angular=degree",
        boundary_encoding_declaration="GeoPackage=UTF-8 normalized",
        boundary_precision_declaration="coordinate_mm=0.001;attribute_decimal=6",
        commitment=crs.CrsCommitment.PUBLIC_MAINLINE,
        default_reference_epoch=2000.0,
        nominal_map_scale=1000.0,
        nominal_resolution_m=0.25,
        max_ground_control_error_m=0.03,
    )


def _remote_task_sheet(task_sheet_id: str) -> crs.CrsRemoteSensingTaskSheet:
    return crs.CrsRemoteSensingTaskSheet(
        task_sheet_id=task_sheet_id,
        display_name="Native task sheet",
        scenario="Deterministic regression",
        workflow_id="workflow:native-task-sheet",
        source_crs_id="EPSG:4326",
        target_crs_id="EPSG:4490",
        source_formats=("GeoTIFF", "COG"),
        target_products=("GeoTIFF", "GeoPackage_report"),
        asset_path="remote_sensing_assets/task_sheets/native-task-sheet",
        dem_cache_id="dem_cache_native",
        commitment=crs.CrsCommitment.PUBLIC_MAINLINE,
        target_gsd_m=0.5,
        metadata_fields=(
            crs.CrsRemoteSensingMetadataField(key="scene_id", value="NATIVE-001"),
            crs.CrsRemoteSensingMetadataField(key="sensor", value="GF7_PMS"),
        ),
        diagnostics=(
            crs.CrsRemoteSensingDiagnostic(
                code="CRS_NATIVE",
                severity="info",
                message="Native formal asset surface is active.",
                diagnostic_tag="crs.native.formal_asset",
            ),
        ),
        version_traces=(
            crs.CrsRemoteSensingVersionTrace(
                version_tag="hala.gis.crs.foundation.v1.native",
                change_note="Native regression surface",
                evidence_asset="remote_sensing_assets/task_sheets/native-task-sheet",
                recorded_at="2026-03-28",
            ),
        ),
    )


def _dem_layer_cache(cache_id: str) -> crs.CrsDemLayerCache:
    return crs.CrsDemLayerCache(
        cache_id=cache_id,
        display_name="Native DEM cache",
        owning_template_id="native-template",
        crs_id="EPSG:4490",
        asset_path=f"terrain_assets/dem_layer_cache/{cache_id}",
        consumers=("desktop_shell.workspace", "task_scheduler"),
        storage_policy="multilevel_pyramid_with_batch_prefetch",
        commitment=crs.CrsCommitment.PUBLIC_MAINLINE,
        min_elevation_m=-10.0,
        max_elevation_m=3200.0,
        levels=(
            crs.CrsDemLayerLevel(
                level_index=0,
                cell_size_m=2.0,
                tile_size=512,
                resample_kernel="bilinear",
                storage_tier="nvme_hot",
            ),
            crs.CrsDemLayerLevel(
                level_index=1,
                cell_size_m=4.0,
                tile_size=256,
                resample_kernel="average",
                storage_tier="ssd_archive",
            ),
        ),
    )


def test_crs_formal_asset_public_surface_prefers_native(monkeypatch):
    _clear_formal_asset_caches()
    try:
        registry_list = _registry_entry("native:list")
        registry_lookup = _registry_entry("native:lookup")
        template_list = _survey_area_template("native-template-list")
        template_lookup = _survey_area_template("native-template-lookup")
        cache_list = _dem_layer_cache("native-dem-cache-list")
        cache_lookup = _dem_layer_cache("native-dem-cache-lookup")
        task_list = _remote_task_sheet("native-task-list")
        task_lookup = _remote_task_sheet("native-task-lookup")

        def _boom(*_args, **_kwargs):
            raise AssertionError("python formal-asset fallback should not run")

        monkeypatch.setattr(crs, "_native_crs_registry_entry_records", lambda: (registry_list,))
        monkeypatch.setattr(
            crs,
            "_native_crs_registry_entry_record_lookup",
            lambda crs_id: registry_lookup if crs_id == "native:lookup" else None,
        )
        monkeypatch.setattr(crs, "_native_crs_survey_area_template_records", lambda: (template_list,))
        monkeypatch.setattr(
            crs,
            "_native_crs_survey_area_template_record_lookup",
            lambda template_id: template_lookup if template_id == "native-template-lookup" else None,
        )
        monkeypatch.setattr(crs, "_native_crs_dem_layer_cache_records", lambda: (cache_list,))
        monkeypatch.setattr(
            crs,
            "_native_crs_dem_layer_cache_record_lookup",
            lambda cache_id: cache_lookup if cache_id == "native-dem-cache-lookup" else None,
        )
        monkeypatch.setattr(
            crs,
            "_native_crs_remote_sensing_task_sheet_records",
            lambda: (task_list,),
        )
        monkeypatch.setattr(
            crs,
            "_native_crs_remote_sensing_task_sheet_record_lookup",
            lambda task_sheet_id: task_lookup if task_sheet_id == "native-task-lookup" else None,
        )
        monkeypatch.setattr(crs, "crs_registry_entries", _boom)
        monkeypatch.setattr(crs, "crs_survey_area_templates", _boom)
        monkeypatch.setattr(crs, "crs_dem_layer_caches", _boom)
        monkeypatch.setattr(crs, "crs_remote_sensing_task_sheets", _boom)

        assert crs.crs_registry_entry_records() == (registry_list,)
        assert crs.crs_survey_area_template_records() == (template_list,)
        assert crs.crs_dem_layer_cache_records() == (cache_list,)
        assert crs.crs_remote_sensing_task_sheet_records() == (task_list,)

        monkeypatch.setattr(crs, "crs_registry_entry_records", _boom)
        monkeypatch.setattr(crs, "crs_survey_area_template_records", _boom)
        monkeypatch.setattr(crs, "crs_dem_layer_cache_records", _boom)
        monkeypatch.setattr(crs, "crs_remote_sensing_task_sheet_records", _boom)

        assert crs.crs_registry_entry_record_lookup("native:lookup") == registry_lookup
        assert (
            crs.crs_survey_area_template_record_lookup("native-template-lookup")
            == template_lookup
        )
        assert crs.crs_dem_layer_cache_record_lookup("native-dem-cache-lookup") == cache_lookup
        assert (
            crs.crs_remote_sensing_task_sheet_record_lookup("native-task-lookup")
            == task_lookup
        )
    finally:
        _clear_formal_asset_caches()


def test_crs_dem_layer_cache_validate_and_format_prefer_native_over_python_fallback(monkeypatch):
    cache = _dem_layer_cache("native-dem-cache")

    def _boom(*_args, **_kwargs):
        raise AssertionError("python DEM cache fallback should not run")

    monkeypatch.setattr(crs, "_native_crs_dem_layer_cache_validate", lambda value: True)
    monkeypatch.setattr(crs, "_native_crs_dem_layer_cache_format", lambda value: "native-detail")
    monkeypatch.setattr(crs, "_python_crs_dem_layer_cache_validate", _boom)
    monkeypatch.setattr(crs, "_python_crs_dem_layer_cache_format", _boom)

    assert crs.crs_dem_layer_cache_validate(cache) is True

    formatted = crs.crs_dem_layer_cache_format(cache)

    assert "cache_id=native-dem-cache" in formatted
    assert "owning_template_id=native-template" in formatted
    assert "crs_id=EPSG:4490" in formatted
    assert "level_count=2" in formatted
    assert "elevation_range_m=-10.000..3200.000" in formatted
    assert "commitment=public_mainline" in formatted


def test_crs_formal_asset_probe_reports_fast_path_exports_without_native_build(monkeypatch):
    fast_path_ops = (
        "crs_registry_entry_records",
        "crs_registry_entry_record_lookup",
        "crs_survey_area_template_records",
        "crs_survey_area_template_record_lookup",
        "crs_dem_layer_cache_records",
        "crs_dem_layer_cache_record_lookup",
        "crs_dem_layer_cache_validate",
        "crs_dem_layer_cache_format",
        "crs_remote_sensing_task_sheet_records",
        "crs_remote_sensing_task_sheet_record_lookup",
    )
    fake_lib = SimpleNamespace(
        hala_gis_crs_registry_count=object(),
        hala_gis_crs_registry_get=object(),
        hala_gis_crs_registry_lookup=object(),
        hala_gis_crs_survey_area_template_count=object(),
        hala_gis_crs_survey_area_template_get=object(),
        hala_gis_crs_survey_area_template_lookup=object(),
        hala_gis_crs_dem_layer_cache_count=object(),
        hala_gis_crs_dem_layer_cache_get=object(),
        hala_gis_crs_dem_layer_cache_lookup=object(),
        hala_gis_crs_dem_layer_cache_validate=object(),
        hala_gis_crs_dem_layer_cache_format=object(),
        hala_gis_crs_remote_task_sheet_count=object(),
        hala_gis_crs_remote_task_sheet_get=object(),
        hala_gis_crs_remote_task_sheet_lookup=object(),
    )

    monkeypatch.setattr(crs, "_load_native_crs_lib", lambda: fake_lib)

    probe = crs.crs_fast_path_probe()
    packet = crs.crs_surface_packet()
    report = crs.crs_backend_report()

    assert geometry.CrsRegistryEntry is crs.CrsRegistryEntry
    assert geometry.CrsSurveyAreaTemplate is crs.CrsSurveyAreaTemplate
    assert geometry.CrsDemLayerCache is crs.CrsDemLayerCache
    assert geometry.CrsRemoteSensingTaskSheet is crs.CrsRemoteSensingTaskSheet
    assert geometry.crs_registry_entry_records is crs.crs_registry_entry_records
    assert geometry.crs_survey_area_template_records is crs.crs_survey_area_template_records
    assert geometry.crs_dem_layer_cache_validate is crs.crs_dem_layer_cache_validate
    assert geometry.crs_dem_layer_cache_format is crs.crs_dem_layer_cache_format
    assert (
        geometry.crs_remote_sensing_task_sheet_records
        is crs.crs_remote_sensing_task_sheet_records
    )
    assert set(fast_path_ops).issubset(packet.operations)
    assert set(fast_path_ops).issubset(report["accelerated_operations"])
    for operation in fast_path_ops:
        assert probe[operation] is True
        assert report["fast_path_probe"][operation] is True
