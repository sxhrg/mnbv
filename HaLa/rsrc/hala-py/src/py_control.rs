use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyPID>()?;
    m.add_class::<PyTransferFunction>()?;
    Ok(())
}

#[pyclass]
struct PyPID {
    kp: f64,
    ki: f64,
    kd: f64,
    integral: f64,
    prev_error: f64,
}

#[pymethods]
impl PyPID {
    #[new]
    fn new(kp: f64, ki: f64, kd: f64) -> Self {
        PyPID { kp, ki, kd, integral: 0.0, prev_error: 0.0 }
    }

    fn update(&mut self, setpoint: f64, measurement: f64, dt: f64) -> f64 {
        let error = setpoint - measurement;
        self.integral += error * dt;
        let derivative = (error - self.prev_error) / dt;
        self.prev_error = error;
        self.kp * error + self.ki * self.integral + self.kd * derivative
    }

    fn reset(&mut self) {
        self.integral = 0.0;
        self.prev_error = 0.0;
    }
}

#[pyclass]
struct PyTransferFunction {
    num: Vec<f64>,
    den: Vec<f64>,
}

#[pymethods]
impl PyTransferFunction {
    #[new]
    fn new(num: Vec<f64>, den: Vec<f64>) -> Self {
        PyTransferFunction { num, den }
    }

    fn dc_gain(&self) -> f64 {
        let num_sum: f64 = self.num.iter().sum();
        let den_sum: f64 = self.den.iter().sum();
        if den_sum.abs() < 1e-15 { return f64::INFINITY; }
        num_sum / den_sum
    }

    fn bode(&self, w_start: f64, w_end: f64, n_points: usize) -> (Vec<f64>, Vec<f64>, Vec<f64>) {
        let mut freqs = Vec::with_capacity(n_points);
        let mut mag_db = Vec::with_capacity(n_points);
        let mut phase_deg = Vec::with_capacity(n_points);
        let log_start = w_start.ln();
        let log_end = w_end.ln();
        for i in 0..n_points {
            let w = (log_start + (log_end - log_start) * i as f64 / (n_points - 1) as f64).exp();
            freqs.push(w);
            // Evaluate H(jw)
            let (nr, ni) = eval_poly_complex(&self.num, 0.0, w);
            let (dr, di) = eval_poly_complex(&self.den, 0.0, w);
            let denom = dr * dr + di * di;
            if denom < 1e-30 { mag_db.push(f64::INFINITY); phase_deg.push(0.0); continue; }
            let hr = (nr * dr + ni * di) / denom;
            let hi = (ni * dr - nr * di) / denom;
            let mag = (hr * hr + hi * hi).sqrt();
            mag_db.push(20.0 * mag.log10());
            phase_deg.push(hi.atan2(hr).to_degrees());
        }
        (freqs, mag_db, phase_deg)
    }
}

fn eval_poly_complex(coeffs: &[f64], s_re: f64, s_im: f64) -> (f64, f64) {
    let n = coeffs.len();
    let mut re = 0.0;
    let mut im = 0.0;
    let mut sr = 1.0;
    let mut si = 0.0;
    for i in (0..n).rev() {
        re += coeffs[i] * sr;
        im += coeffs[i] * si;
        let new_sr = sr * s_re - si * s_im;
        let new_si = sr * s_im + si * s_re;
        sr = new_sr;
        si = new_si;
    }
    (re, im)
}
