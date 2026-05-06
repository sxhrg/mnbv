"""
HaLa Computational Geometry Module

Provides geometric primitives and algorithms.
Optional C acceleration for convex hull, point-in-polygon, and line intersection.
"""

import numpy as _np

import hala._c_bridge as _c_bridge
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    python_surface_backend_packet,
)
from hala.geometry.foundation import (
    HALA_GEOMETRY_FOUNDATION_PACKET,
    HALA_GEOMETRY_WORKSPACE_ENTRY_ID,
    GeometryAcceptanceGate,
    GeometryAcceptanceReport,
    GeometryAcceptanceSample,
    GeometryFoundationPacket,
    GeometryFoundationStage,
    GeometryWorkspaceEntry,
    geometry_acceptance_gates,
    geometry_acceptance_report,
    geometry_acceptance_samples,
    geometry_asset,
    geometry_asset_manifest,
    geometry_asset_names,
    geometry_foundation_manifest,
    geometry_foundation_packet,
    geometry_workspace_entry,
)
from hala.geometry.crs_foundation import (
    HALA_CRS_FOUNDATION_PACKET,
    HALA_CRS_WORKSPACE_ENTRY_ID,
    CrsAcceptanceGate,
    CrsAcceptanceReport,
    CrsArchiveRecord,
    CrsAssetSnapshot,
    CrsBridgePlan,
    CrsCapability,
    CrsCapabilityBoundary,
    CrsCartesianPoint,
    CrsCommitment,
    CrsDemLayerCache,
    CrsDemLayerLevel,
    CrsEllipsoid,
    CrsExecutionChain,
    CrsFormalObject,
    CrsFormatRoute,
    CrsFoundationPacket,
    CrsFoundationStage,
    CrsFreezeSummary,
    CrsFreezeReadinessReport,
    CrsGeodesicForwardResult,
    CrsGeodesicInverseResult,
    CrsGridCorrectionGrid,
    CrsGridCorrectionOffset,
    CrsGridCorrectionResult,
    CrsObjectType,
    CrsProjectionTrace,
    CrsPromotionPlan,
    CrsReferenceRelation,
    CrsPromotionReadiness,
    CrsPublicSample,
    CrsRegistryDiff,
    CrsRegistryEntry,
    CrsRemoteSensingDiagnostic,
    CrsRemoteSensingMetadataField,
    CrsRemoteSensingTaskSheet,
    CrsRemoteSensingVersionTrace,
    CrsSevenParameterResult,
    CrsSevenParameterTransform,
    CrsSharedReusePoint,
    CrsStageDelivery,
    CrsSurveyAreaTemplate,
    CrsTaskTraceReport,
    CrsTemporalReferenceContract,
    CrsWorkflowAssetBundle,
    CrsWorkflowFreezeRecord,
    CrsWorkflowContract,
    CrsWorkspaceAsset,
    CrsWorkspaceCoverage,
    CrsWorkspaceEntry,
    crs_acceptance_gate_format,
    crs_acceptance_gate_lookup,
    crs_acceptance_gates,
    crs_acceptance_report,
    crs_acceptance_report_format,
    crs_acceptance_report_record,
    crs_archive_record_format,
    crs_archive_record_lookup,
    crs_archive_records,
    crs_asset_snapshot_format,
    crs_asset_snapshot_record_lookup,
    crs_asset,
    crs_asset_manifest,
    crs_asset_names,
    crs_backend_report,
    crs_bridge_plans,
    crs_bridge_plan_lookup,
    crs_bridge_plan_records,
    crs_bridge_plan_record_lookup,
    crs_bridge_plan_format,
    crs_fast_path_probe,
    crs_capabilities,
    crs_capability_boundary_format,
    crs_capability_boundary_lookup,
    crs_capability_boundary_records,
    crs_capability_format,
    crs_capability_record_lookup,
    crs_capability_records,
    crs_capability_lookup,
    crs_capability_commitment_split,
    crs_dem_layer_cache_lookup,
    crs_dem_layer_cache_format,
    crs_dem_layer_cache_record_lookup,
    crs_dem_layer_cache_records,
    crs_dem_layer_cache_validate,
    crs_dem_layer_caches,
    crs_ellipsoid_lookup,
    crs_execution_chain_lookup,
    crs_execution_chain_format,
    crs_execution_chain_record_lookup,
    crs_execution_chain_record_for_route,
    crs_execution_chain_records,
    crs_execution_chain_records_for_workflow,
    crs_execution_chains,
    crs_execution_chains_for_capability,
    crs_format_routes,
    crs_format_routes_for_workflow,
    crs_format_route_format,
    crs_format_route_lookup,
    crs_formal_objects,
    crs_formal_object_format,
    crs_formal_object_record_lookup,
    crs_formal_object_records,
    crs_formal_object_lookup,
    crs_foundation_asset_document,
    crs_foundation_asset_document_read,
    crs_foundation_asset_documents,
    crs_foundation_manifest,
    crs_foundation_packet,
    crs_foundation_packet_format,
    crs_foundation_packet_record,
    crs_freeze_summary,
    crs_freeze_summary_format,
    crs_freeze_readiness_report,
    crs_freeze_readiness_report_format,
    crs_geodesic_forward,
    crs_geodesic_forward_format,
    crs_geodesic_inverse,
    crs_geodesic_inverse_format,
    crs_grid_correction_apply,
    crs_grid_correction_grid_lookup,
    crs_grid_correction_grids,
    crs_grid_correction_result_format,
    crs_integration_targets,
    crs_promotion_plan_for_capability,
    crs_promotion_plans,
    crs_promotion_plan_lookup,
    crs_promotion_plan_records,
    crs_promotion_plan_record_lookup,
    crs_promotion_plan_record_for_capability,
    crs_promotion_plan_format,
    crs_promotion_readiness_for_capability,
    crs_promotion_readiness_format,
    crs_promotion_readiness_lookup,
    crs_promotion_readiness_records,
    crs_public_samples,
    crs_public_sample_format,
    crs_public_sample_record_lookup,
    crs_public_sample_records,
    crs_public_sample_lookup,
    crs_reference_profiles,
    crs_reference_relation_format,
    crs_reference_relations,
    crs_reference_relation_records,
    crs_reference_relation_lookup,
    crs_reference_relation_record_lookup,
    crs_registry_compare,
    crs_registry_catalog,
    crs_registry_diff_format,
    crs_registry_compare_pair_lookup,
    crs_registry_compare_pairs,
    crs_registry_compare_pairs_for_crs,
    crs_registry_entry_format,
    crs_registry_entry_record_lookup,
    crs_registry_entry_records,
    crs_registry_entries,
    crs_registry_lookup,
    crs_remote_sensing_task_sheet_record_lookup,
    crs_remote_sensing_task_sheet_records,
    crs_remote_sensing_task_sheet_format,
    crs_remote_sensing_task_sheet_lookup,
    crs_remote_sensing_task_sheets,
    crs_runtime_alignment,
    crs_projection_trace_build,
    crs_projection_trace_build_for_task_sheet,
    crs_projection_trace_format,
    crs_seven_parameter_apply,
    crs_seven_parameter_result_format,
    crs_shared_reuse_points,
    crs_shared_reuse_point_format,
    crs_shared_reuse_point_record_lookup,
    crs_shared_reuse_point_records,
    crs_shared_reuse_point_lookup,
    crs_surface_packet,
    crs_stage_deliveries,
    crs_stage_delivery_format,
    crs_stage_delivery_record_lookup,
    crs_stage_delivery_records,
    crs_stage_delivery_lookup,
    crs_survey_area_template_format,
    crs_survey_area_template_record_lookup,
    crs_survey_area_template_records,
    crs_survey_area_template_lookup,
    crs_survey_area_templates,
    crs_temporal_reference_contract_lookup,
    crs_temporal_reference_contract_format,
    crs_temporal_reference_contract_record_for_owner,
    crs_temporal_reference_contract_record_lookup,
    crs_temporal_reference_contract_records,
    crs_temporal_reference_contract_records_for_workflow,
    crs_temporal_reference_contracts,
    crs_task_trace_report,
    crs_task_trace_report_format,
    crs_task_trace_reports,
    crs_task_trace_reports_for_workflow,
    crs_workflow_asset_bundle,
    crs_workflow_asset_bundle_format,
    crs_workflow_asset_bundles,
    crs_workflow_contracts,
    crs_workflow_contract_format,
    crs_workflow_contract_record_lookup,
    crs_workflow_contract_records,
    crs_workflow_contract_lookup,
    crs_workflow_freeze_record_format,
    crs_workflow_freeze_record_lookup,
    crs_workflow_freeze_records,
    crs_workspace_asset_lookup,
    crs_workspace_asset_format,
    crs_workspace_asset_key,
    crs_workspace_asset_record_lookup,
    crs_workspace_asset_records,
    crs_workspace_archive_ready_asset_keys,
    crs_workspace_archive_ready_asset_records,
    crs_workspace_compare_ready_asset_keys,
    crs_workspace_compare_ready_asset_records,
    crs_workspace_coverage,
    crs_workspace_coverage_format,
    crs_workspace_assets,
    crs_workspace_assets_for_workflow,
    crs_workspace_entry,
    crs_workspace_entry_format,
    crs_workspace_entry_record,
    crs_workspace_trace_ready_asset_keys,
    crs_workspace_trace_ready_asset_records,
)
from hala.geometry.primitives import (
    Point2D, Point3D, Vector2D, Vector3D,
    Line2D, Segment2D, Ray2D,
    Circle, Triangle, Polygon, Rectangle, AABB,
    Plane, Sphere, Box3D,
)
from hala.geometry.algorithms import (
    convex_hull, delaunay_triangulation, voronoi_diagram,
    point_in_polygon, line_intersection, segment_intersection,
    circle_intersection, closest_pair,
    polygon_area, polygon_centroid,
    point_to_line_distance, point_to_segment_distance,
    polygon_clip, minimum_bounding_rectangle,
    triangulate_polygon, boolean_operations,
    kdtree, KDTree,
)

_GEOMETRY_PUBLIC_OPERATIONS = (
    "convex_hull",
    "point_in_polygon",
    "line_intersection",
    "segment_intersection",
    "polygon_area",
    "polygon_centroid",
    "minimum_bounding_rectangle",
    "kdtree",
)

__all__ = [
    # primitives
    "Point2D", "Point3D", "Vector2D", "Vector3D",
    "Line2D", "Segment2D", "Ray2D",
    "Circle", "Triangle", "Polygon", "Rectangle", "AABB",
    "Plane", "Sphere", "Box3D",
    # algorithms
    "convex_hull", "delaunay_triangulation", "voronoi_diagram",
    "point_in_polygon", "line_intersection", "segment_intersection",
    "circle_intersection", "closest_pair",
    "polygon_area", "polygon_centroid",
    "point_to_line_distance", "point_to_segment_distance",
    "polygon_clip", "minimum_bounding_rectangle",
    "triangulate_polygon", "boolean_operations",
    "kdtree", "KDTree",
    "PythonSurfaceBackendPacket",
    "HALA_CRS_FOUNDATION_PACKET",
    "HALA_CRS_WORKSPACE_ENTRY_ID",
    "CrsAcceptanceGate",
    "CrsAcceptanceReport",
    "CrsArchiveRecord",
    "CrsAssetSnapshot",
    "CrsBridgePlan",
    "CrsCapability",
    "CrsCapabilityBoundary",
    "CrsCartesianPoint",
    "CrsCommitment",
    "CrsDemLayerCache",
    "CrsDemLayerLevel",
    "CrsEllipsoid",
    "CrsExecutionChain",
    "CrsFormalObject",
    "CrsFormatRoute",
    "CrsFoundationPacket",
    "CrsFoundationStage",
    "CrsFreezeSummary",
    "CrsFreezeReadinessReport",
    "CrsGeodesicForwardResult",
    "CrsGeodesicInverseResult",
    "CrsGridCorrectionGrid",
    "CrsGridCorrectionOffset",
    "CrsGridCorrectionResult",
    "CrsObjectType",
    "CrsProjectionTrace",
    "CrsPromotionPlan",
    "CrsReferenceRelation",
    "CrsPromotionReadiness",
    "CrsPublicSample",
    "CrsRegistryDiff",
    "CrsRegistryEntry",
    "CrsRemoteSensingDiagnostic",
    "CrsRemoteSensingMetadataField",
    "CrsRemoteSensingTaskSheet",
    "CrsRemoteSensingVersionTrace",
    "CrsSevenParameterResult",
    "CrsSevenParameterTransform",
    "CrsSharedReusePoint",
    "CrsStageDelivery",
    "CrsSurveyAreaTemplate",
    "CrsTaskTraceReport",
    "CrsTemporalReferenceContract",
    "CrsWorkflowAssetBundle",
    "CrsWorkflowFreezeRecord",
    "CrsWorkflowContract",
    "CrsWorkspaceAsset",
    "CrsWorkspaceCoverage",
    "CrsWorkspaceEntry",
    "HALA_GEOMETRY_FOUNDATION_PACKET",
    "HALA_GEOMETRY_WORKSPACE_ENTRY_ID",
    "crs_acceptance_gate_format",
    "crs_acceptance_gate_lookup",
    "crs_acceptance_gates",
    "crs_acceptance_report",
    "crs_acceptance_report_format",
    "crs_acceptance_report_record",
    "crs_archive_record_format",
    "crs_archive_record_lookup",
    "crs_archive_records",
    "crs_asset_snapshot_format",
    "crs_asset_snapshot_record_lookup",
    "crs_asset",
    "crs_asset_manifest",
    "crs_asset_names",
    "crs_backend_report",
    "crs_bridge_plans",
    "crs_bridge_plan_lookup",
    "crs_bridge_plan_records",
    "crs_bridge_plan_record_lookup",
    "crs_bridge_plan_format",
    "crs_fast_path_probe",
    "crs_capabilities",
    "crs_capability_boundary_format",
    "crs_capability_boundary_lookup",
    "crs_capability_boundary_records",
    "crs_capability_format",
    "crs_capability_record_lookup",
    "crs_capability_records",
    "crs_capability_lookup",
    "crs_capability_commitment_split",
    "crs_dem_layer_cache_lookup",
    "crs_dem_layer_cache_format",
    "crs_dem_layer_cache_record_lookup",
    "crs_dem_layer_cache_records",
    "crs_dem_layer_cache_validate",
    "crs_dem_layer_caches",
    "crs_ellipsoid_lookup",
    "crs_execution_chain_lookup",
    "crs_execution_chain_format",
    "crs_execution_chain_record_lookup",
    "crs_execution_chain_record_for_route",
    "crs_execution_chain_records",
    "crs_execution_chain_records_for_workflow",
    "crs_execution_chains",
    "crs_execution_chains_for_capability",
    "crs_format_routes",
    "crs_format_routes_for_workflow",
    "crs_format_route_format",
    "crs_format_route_lookup",
    "crs_formal_objects",
    "crs_formal_object_format",
    "crs_formal_object_record_lookup",
    "crs_formal_object_records",
    "crs_formal_object_lookup",
    "crs_foundation_asset_document",
    "crs_foundation_asset_document_read",
    "crs_foundation_asset_documents",
    "crs_foundation_manifest",
    "crs_foundation_packet",
    "crs_foundation_packet_format",
    "crs_foundation_packet_record",
    "crs_freeze_summary",
    "crs_freeze_summary_format",
    "crs_freeze_readiness_report",
    "crs_freeze_readiness_report_format",
    "crs_geodesic_forward",
    "crs_geodesic_forward_format",
    "crs_geodesic_inverse",
    "crs_geodesic_inverse_format",
    "crs_grid_correction_apply",
    "crs_grid_correction_grid_lookup",
    "crs_grid_correction_grids",
    "crs_grid_correction_result_format",
    "crs_integration_targets",
    "crs_promotion_plan_for_capability",
    "crs_promotion_plans",
    "crs_promotion_plan_lookup",
    "crs_promotion_plan_records",
    "crs_promotion_plan_record_lookup",
    "crs_promotion_plan_record_for_capability",
    "crs_promotion_plan_format",
    "crs_promotion_readiness_for_capability",
    "crs_promotion_readiness_format",
    "crs_promotion_readiness_lookup",
    "crs_promotion_readiness_records",
    "crs_public_samples",
    "crs_public_sample_format",
    "crs_public_sample_record_lookup",
    "crs_public_sample_records",
    "crs_public_sample_lookup",
    "crs_reference_profiles",
    "crs_reference_relation_format",
    "crs_reference_relations",
    "crs_reference_relation_records",
    "crs_reference_relation_lookup",
    "crs_reference_relation_record_lookup",
    "crs_registry_compare",
    "crs_registry_catalog",
    "crs_registry_diff_format",
    "crs_registry_compare_pair_lookup",
    "crs_registry_compare_pairs",
    "crs_registry_compare_pairs_for_crs",
    "crs_registry_entry_format",
    "crs_registry_entry_record_lookup",
    "crs_registry_entry_records",
    "crs_registry_entries",
    "crs_registry_lookup",
    "crs_remote_sensing_task_sheet_record_lookup",
    "crs_remote_sensing_task_sheet_records",
    "crs_remote_sensing_task_sheet_format",
    "crs_remote_sensing_task_sheet_lookup",
    "crs_remote_sensing_task_sheets",
    "crs_runtime_alignment",
    "crs_projection_trace_build",
    "crs_projection_trace_build_for_task_sheet",
    "crs_projection_trace_format",
    "crs_seven_parameter_apply",
    "crs_seven_parameter_result_format",
    "crs_shared_reuse_points",
    "crs_shared_reuse_point_format",
    "crs_shared_reuse_point_record_lookup",
    "crs_shared_reuse_point_records",
    "crs_shared_reuse_point_lookup",
    "crs_surface_packet",
    "crs_stage_deliveries",
    "crs_stage_delivery_format",
    "crs_stage_delivery_record_lookup",
    "crs_stage_delivery_records",
    "crs_stage_delivery_lookup",
    "crs_survey_area_template_format",
    "crs_survey_area_template_record_lookup",
    "crs_survey_area_template_records",
    "crs_survey_area_template_lookup",
    "crs_survey_area_templates",
    "crs_temporal_reference_contract_lookup",
    "crs_temporal_reference_contract_format",
    "crs_temporal_reference_contract_record_for_owner",
    "crs_temporal_reference_contract_record_lookup",
    "crs_temporal_reference_contract_records",
    "crs_temporal_reference_contract_records_for_workflow",
    "crs_temporal_reference_contracts",
    "crs_task_trace_report",
    "crs_task_trace_report_format",
    "crs_task_trace_reports",
    "crs_task_trace_reports_for_workflow",
    "crs_workflow_asset_bundle",
    "crs_workflow_asset_bundle_format",
    "crs_workflow_asset_bundles",
    "crs_workflow_contracts",
    "crs_workflow_contract_format",
    "crs_workflow_contract_record_lookup",
    "crs_workflow_contract_records",
    "crs_workflow_contract_lookup",
    "crs_workflow_freeze_record_format",
    "crs_workflow_freeze_record_lookup",
    "crs_workflow_freeze_records",
    "crs_workspace_asset_lookup",
    "crs_workspace_asset_format",
    "crs_workspace_asset_key",
    "crs_workspace_asset_record_lookup",
    "crs_workspace_asset_records",
    "crs_workspace_archive_ready_asset_keys",
    "crs_workspace_archive_ready_asset_records",
    "crs_workspace_compare_ready_asset_keys",
    "crs_workspace_compare_ready_asset_records",
    "crs_workspace_coverage",
    "crs_workspace_coverage_format",
    "crs_workspace_assets",
    "crs_workspace_assets_for_workflow",
    "crs_workspace_entry",
    "crs_workspace_entry_format",
    "crs_workspace_entry_record",
    "crs_workspace_trace_ready_asset_keys",
    "crs_workspace_trace_ready_asset_records",
    "GeometryAcceptanceGate",
    "GeometryAcceptanceReport",
    "GeometryAcceptanceSample",
    "GeometryFoundationPacket",
    "GeometryFoundationStage",
    "GeometryWorkspaceEntry",
    "geometry_acceptance_gates",
    "geometry_acceptance_report",
    "geometry_acceptance_samples",
    "geometry_asset",
    "geometry_asset_manifest",
    "geometry_asset_names",
    "geometry_surface_packet",
    "geometry_backend_report",
    "geometry_foundation_manifest",
    "geometry_foundation_packet",
    "geometry_workspace_entry",
    "foundation_manifest",
]

# ── C-accelerated fast paths (transparent fallback to Python) ────

_py_convex_hull = convex_hull
_py_point_in_polygon = point_in_polygon
_py_line_intersection = line_intersection


def _load_geom_clib():
    try:
        from hala.backends._clib import get_lib
        return get_lib()
    except Exception:
        pass
    try:
        from hala._c_bridge import _get_lib
        return _get_lib()
    except Exception:
        return None


_clib = _load_geom_clib()


def geometry_surface_packet() -> PythonSurfaceBackendPacket:
    """Return backend/fallback state for the public geometry facade."""
    return python_surface_backend_packet("geometry", _GEOMETRY_PUBLIC_OPERATIONS)


def geometry_backend_report():
    """Summarize accelerated and fallback coverage for the geometry facade."""
    packet = geometry_surface_packet()
    accelerated = {
        "convex_hull": bool(_clib is not None and hasattr(_clib, "hala_geom_convex_hull")),
        "point_in_polygon": bool(_clib is not None and hasattr(_clib, "hala_geom_point_in_polygon")),
        "line_intersection": bool(_clib is not None and hasattr(_clib, "hala_geom_line_intersect")),
    }
    return {
        "public_surface_module": "hala.geometry",
        "surface_packet": packet.to_dict(),
        "accelerated_operations": tuple(name for name, enabled in accelerated.items() if enabled),
        "fast_path_probe": accelerated,
        "python_fallback_contract": "per_operation_try_native_then_delegate_to_python",
        "python_only_operations": tuple(
            op for op in _GEOMETRY_PUBLIC_OPERATIONS if not accelerated.get(op, False)
        ),
    }


if _clib is not None:
    def convex_hull(points, *args, **kwargs):
        """Convex hull with C acceleration.

        Accepts a list of Point2D objects (or any sequence of (x, y)
        pairs).  Returns a list of Point2D forming the hull.
        Falls back to the Python implementation on error.
        """
        try:
            px = _np.ascontiguousarray([p.x if hasattr(p, 'x') else p[0]
                                        for p in points], dtype=_np.float64)
            py = _np.ascontiguousarray([p.y if hasattr(p, 'y') else p[1]
                                        for p in points], dtype=_np.float64)
            hull_indices = _c_bridge.c_convex_hull(px, py)
            if hull_indices is None:
                raise RuntimeError("native convex hull bridge unavailable")
            return [points[i] for i in hull_indices]
        except Exception:
            return _py_convex_hull(points, *args, **kwargs)

    def point_in_polygon(point, polygon, *args, **kwargs):
        """Point-in-polygon test with C acceleration.

        Accepts a Point2D and a Polygon (or any object whose vertices
        expose .x / .y).  Falls back to Python on error.
        """
        try:
            px = float(point.x if hasattr(point, 'x') else point[0])
            py_val = float(point.y if hasattr(point, 'y') else point[1])
            verts = (polygon.vertices if hasattr(polygon, 'vertices')
                     else polygon)
            poly_x = _np.ascontiguousarray(
                [v.x if hasattr(v, 'x') else v[0] for v in verts],
                dtype=_np.float64)
            poly_y = _np.ascontiguousarray(
                [v.y if hasattr(v, 'y') else v[1] for v in verts],
                dtype=_np.float64)
            result = _c_bridge.c_point_in_polygon(px, py_val, poly_x, poly_y)
            if result is None:
                raise RuntimeError("native point-in-polygon bridge unavailable")
            return bool(result)
        except Exception:
            return _py_point_in_polygon(point, polygon, *args, **kwargs)

    def line_intersection(line1, line2, *args, **kwargs):
        """Line-line intersection with C acceleration.

        Accepts two Line2D objects (or objects with .point and
        .direction attributes).  Returns a Point2D or None.
        Falls back to Python on error.
        """
        try:
            p1 = line1.point if hasattr(line1, 'point') else line1
            d1 = line1.direction if hasattr(line1, 'direction') else line1
            p2 = line2.point if hasattr(line2, 'point') else line2
            d2 = line2.direction if hasattr(line2, 'direction') else line2
            line1_end = p1 + d1
            line2_end = p2 + d2
            result = _c_bridge.c_line_intersection(
                float(p1.x),
                float(p1.y),
                float(line1_end.x),
                float(line1_end.y),
                float(p2.x),
                float(p2.y),
                float(line2_end.x),
                float(line2_end.y),
            )
            if result is None:
                return None
            return Point2D(*result)
        except Exception:
            return _py_line_intersection(line1, line2, *args, **kwargs)


def foundation_manifest():
    return geometry_foundation_manifest()
