use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn euler<'py>(py: Python<'py>, y0: Vec<f64>, t_start: f64, t_end: f64, dt: f64) -> (Vec<f64>, Vec<Vec<f64>>) {
        let mut t = t_start;
        let mut y = y0;
        let mut times = vec![t];
        let mut states = vec![y.clone()];
        while t < t_end - dt * 0.5 {
            // Default: dy/dt = -y (placeholder, real usage via callback)
            let dydt: Vec<f64> = y.iter().map(|&yi| -yi).collect();
            for i in 0..y.len() {
                y[i] += dydt[i] * dt;
            }
            t += dt;
            times.push(t);
            states.push(y.clone());
        }
        (times, states)
    }

    #[pyfn(m)]
    fn rk4<'py>(py: Python<'py>, y0: Vec<f64>, t_start: f64, t_end: f64, dt: f64) -> (Vec<f64>, Vec<Vec<f64>>) {
        let mut t = t_start;
        let mut y = y0;
        let n = y.len();
        let mut times = vec![t];
        let mut states = vec![y.clone()];
        while t < t_end - dt * 0.5 {
            // Default: dy/dt = -y
            let k1: Vec<f64> = y.iter().map(|&yi| -yi).collect();
            let y_temp: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * dt * k1[i]).collect();
            let k2: Vec<f64> = y_temp.iter().map(|&yi| -yi).collect();
            let y_temp: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * dt * k2[i]).collect();
            let k3: Vec<f64> = y_temp.iter().map(|&yi| -yi).collect();
            let y_temp: Vec<f64> = (0..n).map(|i| y[i] + dt * k3[i]).collect();
            let k4: Vec<f64> = y_temp.iter().map(|&yi| -yi).collect();
            for i in 0..n {
                y[i] += dt / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
            }
            t += dt;
            times.push(t);
            states.push(y.clone());
        }
        (times, states)
    }

    Ok(())
}
