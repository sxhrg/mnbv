use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn convolve<'py>(py: Python<'py>, a: PyReadonlyArray1<f64>, b: PyReadonlyArray1<f64>) -> PyResult<Bound<'py, PyArray1<f64>>> {
        let sa = a.as_slice()?;
        let sb = b.as_slice()?;
        let n = sa.len() + sb.len() - 1;
        let mut result = vec![0.0; n];
        for i in 0..sa.len() {
            for j in 0..sb.len() {
                result[i + j] += sa[i] * sb[j];
            }
        }
        Ok(result.into_pyarray(py).into())
    }

    #[pyfn(m)]
    fn hann_window<'py>(py: Python<'py>, n: usize) -> Bound<'py, PyArray1<f64>> {
        let pi = std::f64::consts::PI;
        let w: Vec<f64> = (0..n).map(|i| 0.5 * (1.0 - (2.0 * pi * i as f64 / (n - 1) as f64).cos())).collect();
        w.into_pyarray(py)
    }

    Ok(())
}
