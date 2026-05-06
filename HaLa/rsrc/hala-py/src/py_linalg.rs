use pyo3::prelude::*;
use numpy::{PyArray1, PyArray2, PyReadonlyArray1, PyReadonlyArray2, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn solve<'py>(py: Python<'py>, a: PyReadonlyArray2<f64>, b: PyReadonlyArray1<f64>) -> PyResult<Bound<'py, PyArray1<f64>>> {
        let a_vec: Vec<Vec<f64>> = a.as_array().rows().into_iter().map(|r| r.to_vec()).collect();
        let b_vec = b.as_slice()?.to_vec();
        let n = b_vec.len();
        // Gaussian elimination
        let mut aug: Vec<Vec<f64>> = a_vec.iter().enumerate().map(|(i, row)| {
            let mut r = row.clone();
            r.push(b_vec[i]);
            r
        }).collect();
        for col in 0..n {
            let max_row = (col..n).max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap()).unwrap();
            aug.swap(col, max_row);
            if aug[col][col].abs() < 1e-12 { return Err(pyo3::exceptions::PyValueError::new_err("Singular matrix")); }
            for row in (col+1)..n {
                let factor = aug[row][col] / aug[col][col];
                for j in col..=n { aug[row][j] -= factor * aug[col][j]; }
            }
        }
        let mut x = vec![0.0; n];
        for i in (0..n).rev() {
            x[i] = aug[i][n];
            for j in (i+1)..n { x[i] -= aug[i][j] * x[j]; }
            x[i] /= aug[i][i];
        }
        Ok(x.into_pyarray(py).into())
    }

    #[pyfn(m)]
    fn det<'py>(_py: Python<'py>, a: PyReadonlyArray2<f64>) -> PyResult<f64> {
        let shape = a.shape();
        let n = shape[0];
        if n != shape[1] { return Err(pyo3::exceptions::PyValueError::new_err("Square matrix required")); }
        let mut mat: Vec<Vec<f64>> = a.as_array().rows().into_iter().map(|r| r.to_vec()).collect();
        let mut det = 1.0;
        for col in 0..n {
            let max_row = (col..n).max_by(|&i, &j| mat[i][col].abs().partial_cmp(&mat[j][col].abs()).unwrap()).unwrap();
            if max_row != col { mat.swap(col, max_row); det = -det; }
            if mat[col][col].abs() < 1e-15 { return Ok(0.0); }
            det *= mat[col][col];
            for row in (col+1)..n {
                let factor = mat[row][col] / mat[col][col];
                for j in col..n { mat[row][j] -= factor * mat[col][j]; }
            }
        }
        Ok(det)
    }

    #[pyfn(m)]
    fn inv<'py>(py: Python<'py>, a: PyReadonlyArray2<f64>) -> PyResult<Bound<'py, PyArray2<f64>>> {
        let shape = a.shape();
        let n = shape[0];
        if n != shape[1] { return Err(pyo3::exceptions::PyValueError::new_err("Square matrix required")); }
        let mut aug: Vec<Vec<f64>> = Vec::with_capacity(n);
        for (i, row) in a.as_array().rows().into_iter().enumerate() {
            let mut r = row.to_vec();
            for j in 0..n { r.push(if i == j { 1.0 } else { 0.0 }); }
            aug.push(r);
        }
        for col in 0..n {
            let max_row = (col..n).max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap()).unwrap();
            aug.swap(col, max_row);
            if aug[col][col].abs() < 1e-12 { return Err(pyo3::exceptions::PyValueError::new_err("Singular matrix")); }
            let pivot = aug[col][col];
            for j in 0..2*n { aug[col][j] /= pivot; }
            for row in 0..n {
                if row == col { continue; }
                let factor = aug[row][col];
                for j in 0..2*n { aug[row][j] -= factor * aug[col][j]; }
            }
        }
        let result: Vec<f64> = aug.iter().flat_map(|r| r[n..].to_vec()).collect();
        Ok(PyArray2::from_vec2(py, &aug.iter().map(|r| r[n..].to_vec()).collect::<Vec<_>>())?.into())
    }

    #[pyfn(m)]
    fn norm<'py>(_py: Python<'py>, a: PyReadonlyArray1<f64>) -> PyResult<f64> {
        let s = a.as_slice()?;
        Ok(s.iter().map(|x| x * x).sum::<f64>().sqrt())
    }

    #[pyfn(m)]
    fn trace<'py>(_py: Python<'py>, a: PyReadonlyArray2<f64>) -> PyResult<f64> {
        let arr = a.as_array();
        let n = arr.shape()[0].min(arr.shape()[1]);
        Ok((0..n).map(|i| arr[[i, i]]).sum())
    }

    Ok(())
}
