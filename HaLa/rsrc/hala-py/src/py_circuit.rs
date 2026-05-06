use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyCircuit>()?;

    #[pyfn(m)]
    fn series_resistance(resistors: Vec<f64>) -> f64 {
        resistors.iter().sum()
    }

    #[pyfn(m)]
    fn parallel_resistance(resistors: Vec<f64>) -> f64 {
        let sum_inv: f64 = resistors.iter().map(|r| 1.0 / r).sum();
        1.0 / sum_inv
    }

    #[pyfn(m)]
    fn voltage_divider(vin: f64, r1: f64, r2: f64) -> f64 {
        vin * r2 / (r1 + r2)
    }

    #[pyfn(m)]
    fn resonant_frequency(l: f64, c: f64) -> f64 {
        1.0 / (2.0 * std::f64::consts::PI * (l * c).sqrt())
    }

    Ok(())
}

#[pyclass]
struct PyCircuit {
    resistors: Vec<(usize, usize, f64)>,
    voltage_sources: Vec<(usize, usize, f64)>,
    n_nodes: usize,
}

#[pymethods]
impl PyCircuit {
    #[new]
    fn new(n_nodes: usize) -> Self {
        PyCircuit { resistors: Vec::new(), voltage_sources: Vec::new(), n_nodes }
    }

    fn add_resistor(&mut self, n1: usize, n2: usize, r: f64) {
        self.resistors.push((n1, n2, r));
    }

    fn add_voltage_source(&mut self, n_pos: usize, n_neg: usize, v: f64) {
        self.voltage_sources.push((n_pos, n_neg, v));
    }

    fn dc_analysis(&self) -> PyResult<Vec<f64>> {
        let n = self.n_nodes;
        let nv = self.voltage_sources.len();
        let size = n + nv;
        let mut a = vec![vec![0.0; size]; size];
        let mut b = vec![0.0; size];

        // Stamp resistors
        for &(n1, n2, r) in &self.resistors {
            let g = 1.0 / r;
            if n1 > 0 { a[n1 - 1][n1 - 1] += g; }
            if n2 > 0 { a[n2 - 1][n2 - 1] += g; }
            if n1 > 0 && n2 > 0 {
                a[n1 - 1][n2 - 1] -= g;
                a[n2 - 1][n1 - 1] -= g;
            }
        }

        // Stamp voltage sources
        for (i, &(np, nn, v)) in self.voltage_sources.iter().enumerate() {
            let idx = n + i;
            if np > 0 { a[np - 1][idx] += 1.0; a[idx][np - 1] += 1.0; }
            if nn > 0 { a[nn - 1][idx] -= 1.0; a[idx][nn - 1] -= 1.0; }
            b[idx] = v;
        }

        // Solve (only use first n-1 rows if node 0 is ground)
        // Simple Gaussian elimination on the (n-1+nv) system
        let sz = n - 1 + nv;
        let mut aug: Vec<Vec<f64>> = (0..sz).map(|i| {
            let mut row: Vec<f64> = (0..sz).map(|j| a[i][j]).collect();
            row.push(b[i]);
            row
        }).collect();

        for col in 0..sz {
            let max_row = (col..sz).max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap()).unwrap();
            aug.swap(col, max_row);
            if aug[col][col].abs() < 1e-15 {
                return Err(pyo3::exceptions::PyValueError::new_err("Singular matrix"));
            }
            for row in (col + 1)..sz {
                let factor = aug[row][col] / aug[col][col];
                for j in col..=sz { aug[row][j] -= factor * aug[col][j]; }
            }
        }
        let mut x = vec![0.0; sz];
        for i in (0..sz).rev() {
            x[i] = aug[i][sz];
            for j in (i + 1)..sz { x[i] -= aug[i][j] * x[j]; }
            x[i] /= aug[i][i];
        }

        // Return node voltages (node 0 = ground = 0V)
        let mut voltages = vec![0.0];
        voltages.extend_from_slice(&x[..n - 1]);
        Ok(voltages)
    }
}
