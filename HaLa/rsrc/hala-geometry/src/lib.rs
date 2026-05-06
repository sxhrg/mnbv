//! HaLa Geometry — Computational geometry algorithms

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Point2D {
    pub x: f64,
    pub y: f64,
}
#[derive(Clone, Copy, Debug)]
pub struct Point3D {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

pub fn distance_2d(a: &Point2D, b: &Point2D) -> f64 {
    ((a.x - b.x).powi(2) + (a.y - b.y).powi(2)).sqrt()
}
pub fn distance_3d(a: &Point3D, b: &Point3D) -> f64 {
    ((a.x - b.x).powi(2) + (a.y - b.y).powi(2) + (a.z - b.z).powi(2)).sqrt()
}
pub fn cross_2d(o: &Point2D, a: &Point2D, b: &Point2D) -> f64 {
    (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x)
}
pub fn dot_2d(a: &Point2D, b: &Point2D) -> f64 {
    a.x * b.x + a.y * b.y
}

pub fn convex_hull(points: &[Point2D]) -> Vec<Point2D> {
    let mut pts = points.to_vec();
    pts.sort_by(|a, b| {
        a.x.partial_cmp(&b.x)
            .unwrap()
            .then(a.y.partial_cmp(&b.y).unwrap())
    });
    if pts.len() <= 1 {
        return pts;
    }
    let mut hull = Vec::new();
    for &p in &pts {
        while hull.len() >= 2 {
            let n = hull.len();
            if cross_2d(&hull[n - 2], &hull[n - 1], &p) <= 0.0 {
                hull.pop();
            } else {
                break;
            }
        }
        hull.push(p);
    }
    let lower = hull.len() + 1;
    for &p in pts.iter().rev() {
        while hull.len() >= lower {
            let n = hull.len();
            if cross_2d(&hull[n - 2], &hull[n - 1], &p) <= 0.0 {
                hull.pop();
            } else {
                break;
            }
        }
        hull.push(p);
    }
    hull.pop();
    hull
}

pub fn polygon_area(v: &[Point2D]) -> f64 {
    let n = v.len();
    let mut a = 0.0;
    for i in 0..n {
        let j = (i + 1) % n;
        a += v[i].x * v[j].y - v[j].x * v[i].y;
    }
    (a / 2.0).abs()
}

pub fn polygon_centroid(v: &[Point2D]) -> Point2D {
    let n = v.len();
    let mut cx = 0.0;
    let mut cy = 0.0;
    let mut a = 0.0;
    for i in 0..n {
        let j = (i + 1) % n;
        let cross = v[i].x * v[j].y - v[j].x * v[i].y;
        cx += (v[i].x + v[j].x) * cross;
        cy += (v[i].y + v[j].y) * cross;
        a += cross;
    }
    a /= 2.0;
    Point2D {
        x: cx / (6.0 * a),
        y: cy / (6.0 * a),
    }
}

pub fn point_in_polygon(point: &Point2D, polygon: &[Point2D]) -> bool {
    let n = polygon.len();
    let mut inside = false;
    let mut j = n - 1;
    for i in 0..n {
        if ((polygon[i].y > point.y) != (polygon[j].y > point.y))
            && (point.x
                < (polygon[j].x - polygon[i].x) * (point.y - polygon[i].y)
                    / (polygon[j].y - polygon[i].y)
                    + polygon[i].x)
        {
            inside = !inside;
        }
        j = i;
    }
    inside
}

pub fn line_intersection(
    p1: &Point2D,
    p2: &Point2D,
    p3: &Point2D,
    p4: &Point2D,
) -> Option<Point2D> {
    let d = (p1.x - p2.x) * (p3.y - p4.y) - (p1.y - p2.y) * (p3.x - p4.x);
    if d.abs() < 1e-12 {
        return None;
    }
    let t = ((p1.x - p3.x) * (p3.y - p4.y) - (p1.y - p3.y) * (p3.x - p4.x)) / d;
    Some(Point2D {
        x: p1.x + t * (p2.x - p1.x),
        y: p1.y + t * (p2.y - p1.y),
    })
}

fn point_close_2d(a: &Point2D, b: &Point2D) -> bool {
    (a.x - b.x).abs() <= 1e-12 && (a.y - b.y).abs() <= 1e-12
}

fn point_on_segment_2d(point: &Point2D, start: &Point2D, end: &Point2D) -> bool {
    let cross = (end.x - start.x) * (point.y - start.y) - (end.y - start.y) * (point.x - start.x);
    if cross.abs() > 1e-12 {
        return false;
    }
    let min_x = start.x.min(end.x) - 1e-12;
    let max_x = start.x.max(end.x) + 1e-12;
    let min_y = start.y.min(end.y) - 1e-12;
    let max_y = start.y.max(end.y) + 1e-12;
    point.x >= min_x && point.x <= max_x && point.y >= min_y && point.y <= max_y
}

pub fn segment_intersection(
    p1: &Point2D,
    p2: &Point2D,
    p3: &Point2D,
    p4: &Point2D,
) -> Option<Point2D> {
    let tol = 1e-12;
    let r = Point2D {
        x: p2.x - p1.x,
        y: p2.y - p1.y,
    };
    let s = Point2D {
        x: p4.x - p3.x,
        y: p4.y - p3.y,
    };
    let r_len_sq = dot_2d(&r, &r);
    let s_len_sq = dot_2d(&s, &s);
    let seg1_is_point = r_len_sq <= tol * tol;
    let seg2_is_point = s_len_sq <= tol * tol;

    if seg1_is_point && seg2_is_point {
        return if point_close_2d(p1, p3) {
            Some(*p1)
        } else {
            None
        };
    }
    if seg1_is_point {
        return if point_on_segment_2d(p1, p3, p4) {
            Some(*p1)
        } else {
            None
        };
    }
    if seg2_is_point {
        return if point_on_segment_2d(p3, p1, p2) {
            Some(*p3)
        } else {
            None
        };
    }

    let q_minus_p = Point2D {
        x: p3.x - p1.x,
        y: p3.y - p1.y,
    };
    let cross = r.x * s.y - r.y * s.x;
    let q_minus_p_cross_r = q_minus_p.x * r.y - q_minus_p.y * r.x;

    if cross.abs() <= tol {
        if q_minus_p_cross_r.abs() > tol {
            return None;
        }

        let t0 = dot_2d(&q_minus_p, &r) / r_len_sq;
        let t1 = t0 + dot_2d(&s, &r) / r_len_sq;
        let overlap_start = 0.0_f64.max(t0.min(t1));
        let overlap_end = 1.0_f64.min(t0.max(t1));

        if overlap_start > overlap_end + tol {
            return None;
        }
        if (overlap_start - overlap_end).abs() <= tol {
            let t = ((overlap_start + overlap_end) * 0.5).clamp(0.0, 1.0);
            return Some(Point2D {
                x: p1.x + t * r.x,
                y: p1.y + t * r.y,
            });
        }

        let mut shared = Vec::new();
        for candidate in [*p1, *p2, *p3, *p4] {
            if point_on_segment_2d(&candidate, p1, p2)
                && point_on_segment_2d(&candidate, p3, p4)
                && !shared
                    .iter()
                    .any(|existing| point_close_2d(existing, &candidate))
            {
                shared.push(candidate);
            }
        }
        return if shared.len() == 1 {
            Some(shared[0])
        } else {
            None
        };
    }

    let t = (q_minus_p.x * s.y - q_minus_p.y * s.x) / cross;
    let u = (q_minus_p.x * r.y - q_minus_p.y * r.x) / cross;
    if (-tol..=1.0 + tol).contains(&t) && (-tol..=1.0 + tol).contains(&u) {
        let t = t.clamp(0.0, 1.0);
        return Some(Point2D {
            x: p1.x + t * r.x,
            y: p1.y + t * r.y,
        });
    }
    None
}

pub fn point_to_line_distance(p: &Point2D, a: &Point2D, b: &Point2D) -> f64 {
    let num = ((b.x - a.x) * (a.y - p.y) - (a.x - p.x) * (b.y - a.y)).abs();
    let den = distance_2d(a, b);
    if den < 1e-15 {
        distance_2d(p, a)
    } else {
        num / den
    }
}

pub fn closest_pair(points: &[Point2D]) -> (Point2D, Point2D, f64) {
    let mut best = f64::INFINITY;
    let mut pa = points[0];
    let mut pb = points[1];
    // Brute force for small n, divide-and-conquer for large
    let n = points.len();
    if n <= 100 {
        for i in 0..n {
            for j in i + 1..n {
                let d = distance_2d(&points[i], &points[j]);
                if d < best {
                    best = d;
                    pa = points[i];
                    pb = points[j];
                }
            }
        }
    } else {
        let mut sorted = points.to_vec();
        sorted.sort_by(|a, b| a.x.partial_cmp(&b.x).unwrap());
        for i in 0..n {
            for j in i + 1..(i + 8).min(n) {
                let d = distance_2d(&sorted[i], &sorted[j]);
                if d < best {
                    best = d;
                    pa = sorted[i];
                    pb = sorted[j];
                }
            }
        }
    }
    (pa, pb, best)
}

pub fn axis_aligned_bounding_box(points: &[Point2D]) -> (Point2D, Point2D) {
    let mut min = Point2D {
        x: f64::INFINITY,
        y: f64::INFINITY,
    };
    let mut max = Point2D {
        x: f64::NEG_INFINITY,
        y: f64::NEG_INFINITY,
    };
    for p in points {
        if p.x < min.x {
            min.x = p.x;
        }
        if p.y < min.y {
            min.y = p.y;
        }
        if p.x > max.x {
            max.x = p.x;
        }
        if p.y > max.y {
            max.y = p.y;
        }
    }
    (min, max)
}

pub fn cross_3d(a: &Point3D, b: &Point3D) -> Point3D {
    Point3D {
        x: a.y * b.z - a.z * b.y,
        y: a.z * b.x - a.x * b.z,
        z: a.x * b.y - a.y * b.x,
    }
}

pub fn plane_from_points(a: &Point3D, b: &Point3D, c: &Point3D) -> (f64, f64, f64, f64) {
    let ab = Point3D {
        x: b.x - a.x,
        y: b.y - a.y,
        z: b.z - a.z,
    };
    let ac = Point3D {
        x: c.x - a.x,
        y: c.y - a.y,
        z: c.z - a.z,
    };
    let n = cross_3d(&ab, &ac);
    let d = -(n.x * a.x + n.y * a.y + n.z * a.z);
    (n.x, n.y, n.z, d)
}

pub mod crs_freeze {
    pub const CRS_FOUNDATION_PACKET_JSON: &str =
        include_str!("../../../src/hala/geometry/assets/crs_foundation_packet.json");
    pub const CRS_FREEZE_MANIFEST_JSON: &str =
        include_str!("../../../src/hala/geometry/assets/crs_foundation_freeze_manifest.json");
    pub const CRS_REGISTRY_CATALOG_JSON: &str =
        include_str!("../../../src/hala/geometry/assets/crs_registry_catalog.json");

    pub const HALA_CRS_FOUNDATION_PACKET: &str = "P1-GIS-CRS-FOUNDATION-001";
    pub const HALA_CRS_WORKSPACE_ENTRY_ID: &str =
        "workspace_entry.geometry.coordinate_reference_system";

    pub const CRS_PUBLIC_CAPABILITY_IDS: &[&str] = &[
        "crs_registry_asset",
        "survey_area_template_asset",
        "remote_sensing_task_sheet_asset",
        "dem_layer_cache_asset",
        "projection_pipeline_evaluation",
        "temporal_reference_contracts",
    ];

    pub const CRS_INTERNAL_CAPABILITY_IDS: &[&str] = &[
        "ellipsoid_geodesic_mainline",
        "seven_parameter_chain",
        "grid_correction_chain",
        "hardware_promotion_evaluation",
    ];

    pub const CRS_PUBLIC_SAMPLE_IDS: &[&str] = &[
        "national_survey_control_pack",
        "urban_navigation_change_pack",
        "vector_raster_overlay_pack",
        "filegdb_precision_boundary",
    ];

    pub const CRS_REQUIRED_CORE_FORMATS: &[&str] = &[
        "GeoJSON",
        "GeoPackage",
        "GeoTIFF",
        "COG",
        "Shapefile",
        "FileGDB",
    ];

    pub const CRS_RUNTIME_ALIGNMENT_IDS: &[&str] = &[
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
        "optim.autodiff",
        "scheduler.work_stealing",
        "simd.cpu_microkernel",
        "gpu.device_abstraction",
    ];

    pub const CRS_INTEGRATION_TARGET_IDS: &[&str] =
        &["desktop_shell.workspace", "task_scheduler", "project_space"];

    #[derive(Clone, Copy, Debug, PartialEq)]
    pub struct CrsFoundationPacketSnapshot {
        pub packet: &'static str,
        pub stage: &'static str,
        pub version_semantics: &'static str,
        pub workspace_entry_id: &'static str,
        pub public_capability_ids: &'static [&'static str],
        pub internal_capability_ids: &'static [&'static str],
        pub public_sample_ids: &'static [&'static str],
    }

    #[derive(Clone, Copy, Debug, PartialEq)]
    pub struct CrsFreezeManifestSnapshot {
        pub object_type: &'static str,
        pub packet: &'static str,
        pub stage: &'static str,
        pub version_semantics: &'static str,
        pub runtime_alignment_ids: &'static [&'static str],
        pub integration_target_ids: &'static [&'static str],
        pub required_core_formats: &'static [&'static str],
    }

    #[derive(Clone, Copy, Debug, PartialEq)]
    pub struct CrsRegistryEntrySnapshot {
        pub crs_id: &'static str,
        pub display_name: &'static str,
        pub authority: &'static str,
        pub datum_id: &'static str,
        pub coordinate_kind: &'static str,
        pub coordinate_system: &'static str,
        pub projection_pipeline: &'static str,
        pub unit_name: &'static str,
        pub area_of_use: &'static str,
        pub temporal_frame_id: &'static str,
        pub vertical_reference_id: &'static str,
        pub asset_path: &'static str,
        pub comparison_group: &'static str,
        pub srid: i32,
        pub axis_count: i32,
        pub commitment: &'static str,
        pub reference_epoch: f64,
        pub measurement_accuracy_m: f64,
        pub supports_geodesic_mainline: bool,
        pub supports_seven_parameter_chain: bool,
        pub supports_grid_correction_chain: bool,
        pub supports_projection_pipeline_eval: bool,
    }

    pub const CRS_REGISTRY_ENTRIES: &[CrsRegistryEntrySnapshot] = &[
        CrsRegistryEntrySnapshot {
            crs_id: "EPSG:4490",
            display_name: "CGCS2000 Geographic 2D",
            authority: "EPSG",
            datum_id: "CGCS2000",
            coordinate_kind: "geodetic",
            coordinate_system: "ellipsoidal_lat_lon",
            projection_pipeline: "geodetic_identity;ellipsoid_forward_inverse",
            unit_name: "degree",
            area_of_use: "China mainland",
            temporal_frame_id: "CGCS2000_epoch_2000.0",
            vertical_reference_id: "CN2000_HEIGHT",
            asset_path: "coordinate_reference_assets/crs_registry/cgcs2000_geographic",
            comparison_group: "china_surveying",
            srid: 4490,
            axis_count: 2,
            commitment: "public_mainline",
            reference_epoch: 2000.0,
            measurement_accuracy_m: 0.02,
            supports_geodesic_mainline: true,
            supports_seven_parameter_chain: true,
            supports_grid_correction_chain: false,
            supports_projection_pipeline_eval: true,
        },
        CrsRegistryEntrySnapshot {
            crs_id: "HALA:CGCS2000_GK_CM114E",
            display_name: "CGCS2000 / Gauss-Kruger 3 Degree CM 114E",
            authority: "HaLa",
            datum_id: "CGCS2000",
            coordinate_kind: "projected",
            coordinate_system: "east_north",
            projection_pipeline: "gauss_kruger_3deg_cm114e",
            unit_name: "metre",
            area_of_use: "National survey 114E block",
            temporal_frame_id: "CGCS2000_epoch_2000.0",
            vertical_reference_id: "CN2000_HEIGHT",
            asset_path: "coordinate_reference_assets/crs_registry/cgcs2000_gk_cm114e",
            comparison_group: "china_surveying",
            srid: 910114,
            axis_count: 2,
            commitment: "public_mainline",
            reference_epoch: 2000.0,
            measurement_accuracy_m: 0.01,
            supports_geodesic_mainline: true,
            supports_seven_parameter_chain: true,
            supports_grid_correction_chain: true,
            supports_projection_pipeline_eval: true,
        },
        CrsRegistryEntrySnapshot {
            crs_id: "EPSG:4326",
            display_name: "WGS 84 Geographic 2D",
            authority: "EPSG",
            datum_id: "WGS84",
            coordinate_kind: "geodetic",
            coordinate_system: "ellipsoidal_lat_lon",
            projection_pipeline: "geodetic_identity;ellipsoid_forward_inverse",
            unit_name: "degree",
            area_of_use: "Global",
            temporal_frame_id: "WGS84_ensemble_dynamic",
            vertical_reference_id: "EGM96",
            asset_path: "coordinate_reference_assets/crs_registry/wgs84_geographic",
            comparison_group: "global_interop",
            srid: 4326,
            axis_count: 2,
            commitment: "public_mainline",
            reference_epoch: 1984.0,
            measurement_accuracy_m: 2.0,
            supports_geodesic_mainline: true,
            supports_seven_parameter_chain: true,
            supports_grid_correction_chain: false,
            supports_projection_pipeline_eval: true,
        },
        CrsRegistryEntrySnapshot {
            crs_id: "EPSG:3857",
            display_name: "WGS 84 / Pseudo-Mercator",
            authority: "EPSG",
            datum_id: "WGS84",
            coordinate_kind: "projected",
            coordinate_system: "east_north",
            projection_pipeline: "web_mercator_spherical",
            unit_name: "metre",
            area_of_use: "Global web mapping",
            temporal_frame_id: "WGS84_ensemble_dynamic",
            vertical_reference_id: "EGM96",
            asset_path: "coordinate_reference_assets/crs_registry/web_mercator",
            comparison_group: "global_interop",
            srid: 3857,
            axis_count: 2,
            commitment: "public_mainline",
            reference_epoch: 1984.0,
            measurement_accuracy_m: 1.5,
            supports_geodesic_mainline: true,
            supports_seven_parameter_chain: false,
            supports_grid_correction_chain: false,
            supports_projection_pipeline_eval: true,
        },
    ];

    pub fn crs_foundation_packet_json() -> &'static str {
        CRS_FOUNDATION_PACKET_JSON
    }

    pub fn crs_freeze_manifest_json() -> &'static str {
        CRS_FREEZE_MANIFEST_JSON
    }

    pub fn crs_registry_catalog_json() -> &'static str {
        CRS_REGISTRY_CATALOG_JSON
    }

    pub fn load_crs_foundation_packet() -> CrsFoundationPacketSnapshot {
        CrsFoundationPacketSnapshot {
            packet: HALA_CRS_FOUNDATION_PACKET,
            stage: "foundation_frozen",
            version_semantics: "hala.gis.crs.foundation.v1",
            workspace_entry_id: HALA_CRS_WORKSPACE_ENTRY_ID,
            public_capability_ids: CRS_PUBLIC_CAPABILITY_IDS,
            internal_capability_ids: CRS_INTERNAL_CAPABILITY_IDS,
            public_sample_ids: CRS_PUBLIC_SAMPLE_IDS,
        }
    }

    pub fn load_crs_freeze_manifest() -> CrsFreezeManifestSnapshot {
        CrsFreezeManifestSnapshot {
            object_type: "hala.gis.crs_foundation_freeze_manifest",
            packet: HALA_CRS_FOUNDATION_PACKET,
            stage: "foundation_frozen",
            version_semantics: "hala.gis.crs.foundation.v1",
            runtime_alignment_ids: CRS_RUNTIME_ALIGNMENT_IDS,
            integration_target_ids: CRS_INTEGRATION_TARGET_IDS,
            required_core_formats: CRS_REQUIRED_CORE_FORMATS,
        }
    }

    pub fn crs_registry_entries() -> &'static [CrsRegistryEntrySnapshot] {
        CRS_REGISTRY_ENTRIES
    }

    pub fn find_registry_entry(crs_id: &str) -> Option<&'static CrsRegistryEntrySnapshot> {
        CRS_REGISTRY_ENTRIES
            .iter()
            .find(|entry| entry.crs_id == crs_id)
    }

    pub fn crs_core_format_is_covered(format_id: &str) -> bool {
        CRS_REQUIRED_CORE_FORMATS.contains(&format_id)
    }
}

pub use crs_freeze::{
    crs_core_format_is_covered, crs_foundation_packet_json, crs_freeze_manifest_json,
    crs_registry_catalog_json, crs_registry_entries, find_registry_entry,
    load_crs_foundation_packet, load_crs_freeze_manifest, CrsFoundationPacketSnapshot,
    CrsFreezeManifestSnapshot, CrsRegistryEntrySnapshot, CRS_FOUNDATION_PACKET_JSON,
    CRS_FREEZE_MANIFEST_JSON, CRS_INTEGRATION_TARGET_IDS, CRS_PUBLIC_SAMPLE_IDS,
    CRS_REGISTRY_CATALOG_JSON, CRS_REGISTRY_ENTRIES, CRS_REQUIRED_CORE_FORMATS,
    CRS_RUNTIME_ALIGNMENT_IDS, HALA_CRS_FOUNDATION_PACKET, HALA_CRS_WORKSPACE_ENTRY_ID,
};

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_polygon_area() {
        let sq = vec![
            Point2D { x: 0.0, y: 0.0 },
            Point2D { x: 1.0, y: 0.0 },
            Point2D { x: 1.0, y: 1.0 },
            Point2D { x: 0.0, y: 1.0 },
        ];
        assert!((polygon_area(&sq) - 1.0).abs() < 1e-10);
    }
    #[test]
    fn test_convex_hull() {
        let pts = vec![
            Point2D { x: 0.0, y: 0.0 },
            Point2D { x: 1.0, y: 0.0 },
            Point2D { x: 0.5, y: 0.5 },
            Point2D { x: 0.0, y: 1.0 },
            Point2D { x: 1.0, y: 1.0 },
        ];
        let hull = convex_hull(&pts);
        assert_eq!(hull.len(), 4);
    }
    #[test]
    fn test_segment_intersection_handles_collinear_endpoint_touch() {
        let result = segment_intersection(
            &Point2D { x: 0.0, y: 0.0 },
            &Point2D { x: 2.0, y: 0.0 },
            &Point2D { x: 2.0, y: 0.0 },
            &Point2D { x: 4.0, y: 0.0 },
        )
        .unwrap();
        assert!((result.x - 2.0).abs() < 1e-12);
        assert!(result.y.abs() < 1e-12);
    }
    #[test]
    fn test_segment_intersection_rejects_non_unique_overlap() {
        let result = segment_intersection(
            &Point2D { x: 0.0, y: 0.0 },
            &Point2D { x: 3.0, y: 0.0 },
            &Point2D { x: 1.0, y: 0.0 },
            &Point2D { x: 4.0, y: 0.0 },
        );
        assert!(result.is_none());
    }
    #[test]
    fn test_segment_intersection_handles_degenerate_point_segment_contact() {
        let result = segment_intersection(
            &Point2D { x: 1.0, y: 1.0 },
            &Point2D { x: 1.0, y: 1.0 },
            &Point2D { x: 0.0, y: 1.0 },
            &Point2D { x: 2.0, y: 1.0 },
        )
        .unwrap();
        assert!((result.x - 1.0).abs() < 1e-12);
        assert!((result.y - 1.0).abs() < 1e-12);
    }
    #[test]
    fn test_crs_foundation_packet_snapshot_exposes_public_samples() {
        let packet = load_crs_foundation_packet();
        assert_eq!(packet.packet, HALA_CRS_FOUNDATION_PACKET);
        assert_eq!(packet.stage, "foundation_frozen");
        assert!(!packet.public_sample_ids.is_empty());
        assert!(packet
            .public_sample_ids
            .contains(&"national_survey_control_pack"));
        assert!(crs_foundation_packet_json().contains("\"public_sample_ids\""));
    }
    #[test]
    fn test_crs_freeze_manifest_snapshot_exposes_required_contracts() {
        let manifest = load_crs_freeze_manifest();
        assert_eq!(manifest.packet, HALA_CRS_FOUNDATION_PACKET);
        assert!(manifest
            .runtime_alignment_ids
            .contains(&"runtime.error_model"));
        assert!(manifest.required_core_formats.contains(&"GeoPackage"));
        assert!(crs_core_format_is_covered("FileGDB"));
        assert!(crs_freeze_manifest_json().contains("\"public_samples\""));
        assert!(crs_freeze_manifest_json().contains("\"delivery_public_samples\""));
    }
    #[test]
    fn test_crs_registry_entry_lookup_exposes_formal_asset_path() {
        let entry = find_registry_entry("EPSG:4490").unwrap();
        assert_eq!(entry.display_name, "CGCS2000 Geographic 2D");
        assert_eq!(
            entry.asset_path,
            "coordinate_reference_assets/crs_registry/cgcs2000_geographic"
        );
        assert!(entry.supports_projection_pipeline_eval);
        assert!(crs_registry_catalog_json().contains("\"EPSG:4490\""));
        assert!(find_registry_entry("EPSG:999999").is_none());
    }
}
