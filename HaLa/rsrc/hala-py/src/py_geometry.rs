use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn convex_hull(points: Vec<(f64, f64)>) -> Vec<(f64, f64)> {
        let mut pts = points.clone();
        pts.sort_by(|a, b| a.0.partial_cmp(&b.0).unwrap().then(a.1.partial_cmp(&b.1).unwrap()));
        if pts.len() <= 1 { return pts; }
        let mut hull = Vec::new();
        // Lower hull
        for &p in &pts {
            while hull.len() >= 2 {
                let a: (f64, f64) = hull[hull.len() - 2];
                let b: (f64, f64) = hull[hull.len() - 1];
                if (b.0 - a.0) * (p.1 - a.1) - (b.1 - a.1) * (p.0 - a.0) <= 0.0 {
                    hull.pop();
                } else { break; }
            }
            hull.push(p);
        }
        // Upper hull
        let lower_len = hull.len() + 1;
        for &p in pts.iter().rev() {
            while hull.len() >= lower_len {
                let a: (f64, f64) = hull[hull.len() - 2];
                let b: (f64, f64) = hull[hull.len() - 1];
                if (b.0 - a.0) * (p.1 - a.1) - (b.1 - a.1) * (p.0 - a.0) <= 0.0 {
                    hull.pop();
                } else { break; }
            }
            hull.push(p);
        }
        hull.pop();
        hull
    }

    #[pyfn(m)]
    fn polygon_area(vertices: Vec<(f64, f64)>) -> f64 {
        let n = vertices.len();
        let mut area = 0.0;
        for i in 0..n {
            let j = (i + 1) % n;
            area += vertices[i].0 * vertices[j].1;
            area -= vertices[j].0 * vertices[i].1;
        }
        (area / 2.0).abs()
    }

    #[pyfn(m)]
    fn point_in_polygon(px: f64, py: f64, polygon: Vec<(f64, f64)>) -> bool {
        let n = polygon.len();
        let mut inside = false;
        let mut j = n - 1;
        for i in 0..n {
            let (xi, yi) = polygon[i];
            let (xj, yj) = polygon[j];
            if ((yi > py) != (yj > py)) && (px < (xj - xi) * (py - yi) / (yj - yi) + xi) {
                inside = !inside;
            }
            j = i;
        }
        inside
    }

    #[pyfn(m)]
    fn distance_2d(x1: f64, y1: f64, x2: f64, y2: f64) -> f64 {
        ((x2 - x1).powi(2) + (y2 - y1).powi(2)).sqrt()
    }

    Ok(())
}
