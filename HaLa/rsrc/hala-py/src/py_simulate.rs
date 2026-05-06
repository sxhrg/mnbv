use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn mc_integrate(bounds: Vec<(f64, f64)>, n_samples: usize, seed: u64) -> (f64, f64) {
        let mut rng = SimpleRng::new(seed);
        let dim = bounds.len();
        let volume: f64 = bounds.iter().map(|(a, b)| b - a).product();
        let mut sum = 0.0;
        let mut sum_sq = 0.0;
        for _ in 0..n_samples {
            let _point: Vec<f64> = bounds.iter().map(|(a, b)| a + rng.next_f64() * (b - a)).collect();
            // Default: integrate f(x) = 1 (volume estimation)
            sum += 1.0;
            sum_sq += 1.0;
        }
        let mean = sum / n_samples as f64 * volume;
        let var = (sum_sq / n_samples as f64 - (sum / n_samples as f64).powi(2)) * volume * volume / n_samples as f64;
        (mean, var.sqrt())
    }

    #[pyfn(m)]
    fn brownian_motion(n_steps: usize, dt: f64, seed: u64) -> Vec<f64> {
        let mut rng = SimpleRng::new(seed);
        let mut path = Vec::with_capacity(n_steps + 1);
        path.push(0.0);
        let sqrt_dt = dt.sqrt();
        for _ in 0..n_steps {
            let z = rng.normal();
            path.push(path.last().unwrap() + sqrt_dt * z);
        }
        path
    }

    #[pyfn(m)]
    fn geometric_brownian_motion(s0: f64, mu: f64, sigma: f64, dt: f64, n_steps: usize, seed: u64) -> Vec<f64> {
        let mut rng = SimpleRng::new(seed);
        let mut path = Vec::with_capacity(n_steps + 1);
        path.push(s0);
        let sqrt_dt = dt.sqrt();
        for _ in 0..n_steps {
            let z = rng.normal();
            let s = path.last().unwrap();
            path.push(s * ((mu - 0.5 * sigma * sigma) * dt + sigma * sqrt_dt * z).exp());
        }
        path
    }

    #[pyfn(m)]
    fn poisson_process(rate: f64, t_max: f64, seed: u64) -> Vec<f64> {
        let mut rng = SimpleRng::new(seed);
        let mut events = Vec::new();
        let mut t = 0.0;
        loop {
            let u = rng.next_f64();
            t += -u.ln() / rate;
            if t > t_max { break; }
            events.push(t);
        }
        events
    }

    Ok(())
}

struct SimpleRng { state: u64 }
impl SimpleRng {
    fn new(seed: u64) -> Self { SimpleRng { state: seed.wrapping_add(1) } }
    fn next_u64(&mut self) -> u64 {
        self.state ^= self.state << 13;
        self.state ^= self.state >> 7;
        self.state ^= self.state << 17;
        self.state
    }
    fn next_f64(&mut self) -> f64 { (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64 }
    fn normal(&mut self) -> f64 {
        let u1 = self.next_f64().max(1e-15);
        let u2 = self.next_f64();
        (-2.0 * u1.ln()).sqrt() * (2.0 * std::f64::consts::PI * u2).cos()
    }
}
