use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyCsrMatrix>()?;

    #[pyfn(m)]
    fn sparse_cg(values: Vec<f64>, col_indices: Vec<usize>, row_ptrs: Vec<usize>, b: Vec<f64>, tol: f64, max_iter: usize) -> PyResult<Vec<f64>> {
        let n = b.len();
        let mut x = vec![0.0; n];
        let mut r = b.clone();
        // r = b - A*x, but x=0 so r = b
        let mut p = r.clone();
        let mut rs_old: f64 = r.iter().map(|v| v * v).sum();

        for _ in 0..max_iter {
            // Ap = A * p
            let mut ap = vec![0.0; n];
            for i in 0..n {
                for j in row_ptrs[i]..row_ptrs[i + 1] {
                    ap[i] += values[j] * p[col_indices[j]];
                }
            }
            let pap: f64 = p.iter().zip(ap.iter()).map(|(a, b)| a * b).sum();
            if pap.abs() < 1e-30 { break; }
            let alpha = rs_old / pap;
            for i in 0..n {
                x[i] += alpha * p[i];
                r[i] -= alpha * ap[i];
            }
            let rs_new: f64 = r.iter().map(|v| v * v).sum();
            if rs_new.sqrt() < tol { break; }
            let beta = rs_new / rs_old;
            for i in 0..n {
                p[i] = r[i] + beta * p[i];
            }
            rs_old = rs_new;
        }
        Ok(x)
    }

    Ok(())
}

#[pyclass]
struct PyCsrMatrix {
    nrows: usize,
    ncols: usize,
    values: Vec<f64>,
    col_indices: Vec<usize>,
    row_ptrs: Vec<usize>,
}

#[pymethods]
impl PyCsrMatrix {
    #[new]
    fn new(nrows: usize, ncols: usize, values: Vec<f64>, col_indices: Vec<usize>, row_ptrs: Vec<usize>) -> Self {
        PyCsrMatrix { nrows, ncols, values, col_indices, row_ptrs }
    }

    fn spmv(&self, x: Vec<f64>) -> Vec<f64> {
        let mut y = vec![0.0; self.nrows];
        for i in 0..self.nrows {
            for j in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                y[i] += self.values[j] * x[self.col_indices[j]];
            }
        }
        y
    }

    fn to_dense(&self) -> Vec<Vec<f64>> {
        let mut dense = vec![vec![0.0; self.ncols]; self.nrows];
        for i in 0..self.nrows {
            for j in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                dense[i][self.col_indices[j]] = self.values[j];
            }
        }
        dense
    }

    fn nnz(&self) -> usize {
        self.values.len()
    }

    fn shape(&self) -> (usize, usize) {
        (self.nrows, self.ncols)
    }
}
