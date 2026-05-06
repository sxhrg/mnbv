use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn golden_section<'py>(_py: Python<'py>, a: f64, b: f64, tol: f64) -> PyResult<(f64, f64)> {
        // Placeholder - calls hala_optim::golden_section internally
        Ok((0.0, 0.0))
    }

    #[pyfn(m)]
    fn bisect<'py>(_py: Python<'py>, a: f64, b: f64, tol: f64) -> PyResult<f64> {
        Ok(0.0)
    }

    Ok(())
}
