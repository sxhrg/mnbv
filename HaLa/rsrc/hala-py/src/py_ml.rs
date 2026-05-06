use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyKMeans>()?;
    Ok(())
}

#[pyclass]
struct PyKMeans {
    k: usize,
    centroids: Vec<Vec<f64>>,
    max_iter: usize,
}

#[pymethods]
impl PyKMeans {
    #[new]
    fn new(k: usize, max_iter: Option<usize>) -> Self {
        PyKMeans { k, centroids: Vec::new(), max_iter: max_iter.unwrap_or(100) }
    }

    fn fit(&mut self, data: Vec<Vec<f64>>) -> PyResult<()> {
        if data.is_empty() { return Err(pyo3::exceptions::PyValueError::new_err("Empty data")); }
        let n = data.len();
        let d = data[0].len();
        // Initialize centroids (first k points)
        self.centroids = data[..self.k.min(n)].to_vec();
        for _ in 0..self.max_iter {
            // Assign
            let mut assignments = vec![0usize; n];
            for (i, point) in data.iter().enumerate() {
                let mut best = 0;
                let mut best_dist = f64::MAX;
                for (j, c) in self.centroids.iter().enumerate() {
                    let dist: f64 = point.iter().zip(c.iter()).map(|(a, b)| (a - b).powi(2)).sum();
                    if dist < best_dist { best_dist = dist; best = j; }
                }
                assignments[i] = best;
            }
            // Update
            let mut new_centroids = vec![vec![0.0; d]; self.k];
            let mut counts = vec![0usize; self.k];
            for (i, point) in data.iter().enumerate() {
                let c = assignments[i];
                counts[c] += 1;
                for j in 0..d { new_centroids[c][j] += point[j]; }
            }
            for j in 0..self.k {
                if counts[j] > 0 {
                    for dim in 0..d { new_centroids[j][dim] /= counts[j] as f64; }
                }
            }
            self.centroids = new_centroids;
        }
        Ok(())
    }

    fn predict(&self, data: Vec<Vec<f64>>) -> Vec<usize> {
        data.iter().map(|point| {
            self.centroids.iter().enumerate()
                .min_by(|(_, a), (_, b)| {
                    let da: f64 = point.iter().zip(a.iter()).map(|(x, y)| (x - y).powi(2)).sum();
                    let db: f64 = point.iter().zip(b.iter()).map(|(x, y)| (x - y).powi(2)).sum();
                    da.partial_cmp(&db).unwrap()
                })
                .map(|(i, _)| i).unwrap_or(0)
        }).collect()
    }
}
