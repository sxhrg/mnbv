use pyo3::prelude::*;
use numpy::{PyArray2, PyReadonlyArray2, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn gaussian_blur<'py>(py: Python<'py>, img: PyReadonlyArray2<f64>, sigma: f64) -> PyResult<Bound<'py, PyArray2<f64>>> {
        let arr = img.as_array();
        let (h, w) = (arr.shape()[0], arr.shape()[1]);
        let ks = ((sigma * 6.0).ceil() as usize) | 1;
        let half = ks / 2;
        // Build kernel
        let mut kernel = vec![0.0; ks];
        let mut sum = 0.0;
        for i in 0..ks {
            let x = i as f64 - half as f64;
            kernel[i] = (-x * x / (2.0 * sigma * sigma)).exp();
            sum += kernel[i];
        }
        for k in kernel.iter_mut() { *k /= sum; }
        // Separable: horizontal then vertical
        let mut temp = vec![vec![0.0; w]; h];
        for y in 0..h {
            for x in 0..w {
                let mut val = 0.0;
                for k in 0..ks {
                    let xx = (x as i64 + k as i64 - half as i64).max(0).min(w as i64 - 1) as usize;
                    val += arr[[y, xx]] * kernel[k];
                }
                temp[y][x] = val;
            }
        }
        let mut result = vec![vec![0.0; w]; h];
        for y in 0..h {
            for x in 0..w {
                let mut val = 0.0;
                for k in 0..ks {
                    let yy = (y as i64 + k as i64 - half as i64).max(0).min(h as i64 - 1) as usize;
                    val += temp[yy][x] * kernel[k];
                }
                result[y][x] = val;
            }
        }
        Ok(PyArray2::from_vec2(py, &result)?.into())
    }

    Ok(())
}
