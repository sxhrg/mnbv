use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn mean<'py>(_py: Python<'py>, data: PyReadonlyArray1<f64>) -> PyResult<f64> {
        let s = data.as_slice()?;
        if s.is_empty() { return Err(pyo3::exceptions::PyValueError::new_err("Empty array")); }
        Ok(s.iter().sum::<f64>() / s.len() as f64)
    }

    #[pyfn(m)]
    fn variance<'py>(_py: Python<'py>, data: PyReadonlyArray1<f64>, ddof: usize) -> PyResult<f64> {
        let s = data.as_slice()?;
        let n = s.len();
        if n <= ddof { return Err(pyo3::exceptions::PyValueError::new_err("Not enough data")); }
        let mean = s.iter().sum::<f64>() / n as f64;
        Ok(s.iter().map(|x| (x - mean).powi(2)).sum::<f64>() / (n - ddof) as f64)
    }

    #[pyfn(m)]
    fn std_dev<'py>(_py: Python<'py>, data: PyReadonlyArray1<f64>, ddof: usize) -> PyResult<f64> {
        let s = data.as_slice()?;
        let n = s.len();
        if n <= ddof { return Err(pyo3::exceptions::PyValueError::new_err("Not enough data")); }
        let mean = s.iter().sum::<f64>() / n as f64;
        Ok((s.iter().map(|x| (x - mean).powi(2)).sum::<f64>() / (n - ddof) as f64).sqrt())
    }

    #[pyfn(m)]
    fn median<'py>(_py: Python<'py>, data: PyReadonlyArray1<f64>) -> PyResult<f64> {
        let mut s = data.as_slice()?.to_vec();
        s.sort_by(|a, b| a.partial_cmp(b).unwrap());
        let n = s.len();
        if n == 0 { return Err(pyo3::exceptions::PyValueError::new_err("Empty array")); }
        Ok(if n % 2 == 0 { (s[n/2 - 1] + s[n/2]) / 2.0 } else { s[n/2] })
    }

    #[pyfn(m)]
    fn correlation<'py>(_py: Python<'py>, x: PyReadonlyArray1<f64>, y: PyReadonlyArray1<f64>) -> PyResult<f64> {
        let xs = x.as_slice()?;
        let ys = y.as_slice()?;
        let n = xs.len().min(ys.len()) as f64;
        let mx = xs.iter().sum::<f64>() / n;
        let my = ys.iter().sum::<f64>() / n;
        let cov: f64 = xs.iter().zip(ys.iter()).map(|(a, b)| (a - mx) * (b - my)).sum();
        let sx: f64 = xs.iter().map(|a| (a - mx).powi(2)).sum::<f64>().sqrt();
        let sy: f64 = ys.iter().map(|b| (b - my).powi(2)).sum::<f64>().sqrt();
        if sx < 1e-15 || sy < 1e-15 { return Ok(0.0); }
        Ok(cov / (sx * sy))
    }

    Ok(())
}
