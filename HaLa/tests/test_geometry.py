"""Geometry foundation regression tests."""

from pathlib import Path
import ctypes
import json

import numpy as np

import hala
import hala._c_bridge as c_bridge


ROOT = Path(__file__).resolve().parents[1]


def test_geometry_foundation_packet_tracks_public_surface_and_assets():
    packet = hala.geometry.geometry_foundation_packet()
    workspace = hala.geometry.geometry_workspace_entry()
    manifest = hala.geometry.geometry_foundation_manifest()
    gate_ids = tuple(gate.gate_id for gate in packet.acceptance_gates)
    sample_ids = tuple(sample.sample_id for sample in packet.acceptance_samples)

    assert callable(hala.geometry.geometry_foundation_manifest)
    assert packet.packet == "P1-GEOMETRY-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "hala.geometry.foundation.v1"
    assert packet.surface_packet.surface == "geometry"
    assert packet.acceptance_report.passed is True
    assert len(packet.acceptance_gates) == 4
    assert "geometry_segment_intersection_regression" in gate_ids
    assert len(packet.acceptance_samples) == 4
    assert "geometry_segment_intersection_reference" in sample_ids
    assert "geometry_backend_report" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.geometry.computational_geometry"
    assert len(workspace.public_sample_ids) == 4
    assert "geometry_segment_intersection_reference" in workspace.public_sample_ids
    assert manifest["workspace_entry_id"] == workspace.entry_id


def test_geometry_foundation_assets_track_packet_and_workspace():
    packet_asset = json.loads(
        (ROOT / "src/hala/geometry/assets/geometry_foundation_packet.json").read_text(encoding="utf-8")
    )
    workspace_asset = json.loads(
        (ROOT / "src/hala/geometry/assets/geometry_workspace_entry.json").read_text(encoding="utf-8")
    )

    assert packet_asset["packet"] == "P1-GEOMETRY-FOUNDATION-001"
    assert workspace_asset["entry_id"] == "workspace_entry.geometry.computational_geometry"


def test_crs_foundation_packet_tracks_public_surface_and_assets():
    packet = hala.geometry.crs_foundation_packet_record()
    workspace = hala.geometry.crs_workspace_entry_record()
    manifest = hala.geometry.crs_foundation_manifest()
    readiness = hala.geometry.crs_freeze_readiness_report()

    assert callable(hala.geometry.crs_foundation_manifest)
    assert packet.packet == "P1-GIS-CRS-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_semantics == "hala.gis.crs.foundation.v1"
    assert "crs_registry_asset" in packet.public_capabilities
    assert len(packet.asset_paths) == 11
    assert "src/hala/geometry/assets/crs_temporal_reference_contracts.json" in packet.asset_paths
    assert "temporal_reference_trace_completeness" in packet.acceptance_gate_ids
    assert workspace.entry_id == "workspace_entry.geometry.coordinate_reference_system"
    assert workspace.acceptance_report.all_passed is True
    assert len(workspace.compare_ready_assets) == 12
    assert len(workspace.archive_ready_assets) == 12
    assert manifest["workspace_entry_id"] == workspace.entry_id
    assert readiness.status == "ready"


def test_crs_foundation_assets_track_packet_and_workspace():
    packet_asset = json.loads(
        (ROOT / "src/hala/geometry/assets/crs_foundation_packet.json").read_text(encoding="utf-8")
    )
    workspace_asset = json.loads(
        (ROOT / "src/hala/geometry/assets/crs_workspace_entry.json").read_text(encoding="utf-8")
    )

    assert packet_asset["packet"] == "P1-GIS-CRS-FOUNDATION-001"
    assert workspace_asset["entry_id"] == "workspace_entry.geometry.coordinate_reference_system"


def test_crs_dem_layer_cache_formal_asset_smoke():
    cache = hala.geometry.crs_dem_layer_cache_record_lookup("dem_cache_remote_sensing")

    assert cache is not None
    assert hala.geometry.crs_dem_layer_cache_validate(cache) is True

    summary = hala.geometry.crs_dem_layer_cache_format(cache)

    assert "cache_id=dem_cache_remote_sensing" in summary
    assert "owning_template_id=remote_sensing_interpretation_block" in summary
    assert "crs_id=EPSG:4490" in summary
    assert "level_count=4" in summary
    assert "elevation_range_m=-50.000..8848.000" in summary
    assert "commitment=public_mainline" in summary


def test_c_convex_hull_bridge_reads_output_size_pointer(monkeypatch):
    class FakeLib:
        def hala_geom_convex_hull(self, px, py, n, hull, hull_size):
            hull_view = np.ctypeslib.as_array(hull, shape=(n,))
            hull_view[:4] = [0, 1, 2, 3]
            ctypes.cast(hull_size, ctypes.POINTER(ctypes.c_int)).contents.value = 4

    monkeypatch.setattr(c_bridge, "_get_lib", lambda: FakeLib())

    result = c_bridge.c_convex_hull(
        np.array([0.0, 2.0, 2.0, 0.0, 1.0]),
        np.array([0.0, 0.0, 2.0, 2.0, 1.0]),
    )

    assert np.array_equal(result, np.array([0, 1, 2, 3], dtype=np.int32))
