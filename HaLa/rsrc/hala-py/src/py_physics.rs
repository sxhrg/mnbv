use pyo3::prelude::*;
use std::f64::consts::PI;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    // Physical constants
    m.add("C_LIGHT", 299_792_458.0)?;
    m.add("G_GRAV", 6.674e-11)?;
    m.add("H_PLANCK", 6.626e-34)?;
    m.add("K_BOLTZMANN", 1.381e-23)?;
    m.add("E_CHARGE", 1.602e-19)?;
    m.add("EPSILON_0", 8.854e-12)?;

    #[pyfn(m)]
    fn projectile(v0: f64, angle_deg: f64, dt: f64) -> Vec<(f64, f64)> {
        let g = 9.81;
        let angle = angle_deg.to_radians();
        let mut x = 0.0;
        let mut y = 0.0;
        let mut vx = v0 * angle.cos();
        let mut vy = v0 * angle.sin();
        let mut trajectory = vec![(x, y)];
        loop {
            x += vx * dt;
            vy -= g * dt;
            y += vy * dt;
            if y < 0.0 { break; }
            trajectory.push((x, y));
        }
        trajectory
    }

    #[pyfn(m)]
    fn harmonic_oscillator(x0: f64, v0: f64, omega: f64, t: Vec<f64>) -> Vec<f64> {
        t.iter().map(|&ti| {
            x0 * (omega * ti).cos() + (v0 / omega) * (omega * ti).sin()
        }).collect()
    }

    #[pyfn(m)]
    fn pendulum(theta0: f64, omega0: f64, length: f64, g: f64, dt: f64, n_steps: usize) -> Vec<(f64, f64)> {
        let mut theta = theta0;
        let mut omega = omega0;
        let mut result = Vec::with_capacity(n_steps);
        for _ in 0..n_steps {
            result.push((theta, omega));
            let alpha = -(g / length) * theta.sin();
            omega += alpha * dt;
            theta += omega * dt;
        }
        result
    }

    #[pyfn(m)]
    fn coulomb_force(q1: f64, q2: f64, r: f64) -> f64 {
        let k = 8.9875e9;
        k * q1 * q2 / (r * r)
    }

    #[pyfn(m)]
    fn lorentz_factor(v: f64) -> f64 {
        let c = 299_792_458.0;
        1.0 / (1.0 - (v / c).powi(2)).sqrt()
    }

    #[pyfn(m)]
    fn planck_radiation(wavelength: f64, temperature: f64) -> f64 {
        let h = 6.626e-34;
        let c = 299_792_458.0;
        let kb = 1.381e-23;
        let a = 2.0 * h * c * c / wavelength.powi(5);
        let b = (h * c / (wavelength * kb * temperature)).exp() - 1.0;
        a / b
    }

    #[pyfn(m)]
    fn nbody_step(positions: Vec<(f64, f64, f64)>, velocities: Vec<(f64, f64, f64)>, masses: Vec<f64>, dt: f64) -> (Vec<(f64, f64, f64)>, Vec<(f64, f64, f64)>) {
        let g = 6.674e-11;
        let n = positions.len();
        let mut acc = vec![(0.0f64, 0.0f64, 0.0f64); n];
        for i in 0..n {
            for j in 0..n {
                if i == j { continue; }
                let dx = positions[j].0 - positions[i].0;
                let dy = positions[j].1 - positions[i].1;
                let dz = positions[j].2 - positions[i].2;
                let r2 = dx * dx + dy * dy + dz * dz + 1e-10;
                let r = r2.sqrt();
                let f = g * masses[j] / (r2 * r);
                acc[i].0 += f * dx;
                acc[i].1 += f * dy;
                acc[i].2 += f * dz;
            }
        }
        let new_vel: Vec<_> = velocities.iter().zip(acc.iter()).map(|(v, a)| {
            (v.0 + a.0 * dt, v.1 + a.1 * dt, v.2 + a.2 * dt)
        }).collect();
        let new_pos: Vec<_> = positions.iter().zip(new_vel.iter()).map(|(p, v)| {
            (p.0 + v.0 * dt, p.1 + v.1 * dt, p.2 + v.2 * dt)
        }).collect();
        (new_pos, new_vel)
    }

    Ok(())
}
