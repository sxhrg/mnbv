//! HaLa Physics — Classical mechanics, electromagnetism, thermodynamics, relativity

use std::f64::consts::PI;

pub mod finite_volume;
pub use finite_volume::*;

// ── Constants ──

pub const C_LIGHT: f64 = 299_792_458.0;
pub const G_GRAV: f64 = 6.674e-11;
pub const H_PLANCK: f64 = 6.626e-34;
pub const HBAR: f64 = 1.0546e-34;
pub const K_BOLTZMANN: f64 = 1.381e-23;
pub const E_CHARGE: f64 = 1.602e-19;
pub const EPSILON_0: f64 = 8.854e-12;
pub const MU_0: f64 = 1.2566e-6;
pub const M_ELECTRON: f64 = 9.109e-31;
pub const M_PROTON: f64 = 1.673e-27;
pub const STEFAN_BOLTZMANN: f64 = 5.670e-8;

// ── Mechanics ──

pub fn projectile(v0: f64, angle_deg: f64, g: f64, dt: f64) -> Vec<(f64, f64)> {
    let angle = angle_deg.to_radians();
    let (mut x, mut y) = (0.0, 0.0);
    let (mut vx, mut vy) = (v0 * angle.cos(), v0 * angle.sin());
    let mut traj = vec![(x, y)];
    loop {
        x += vx * dt;
        vy -= g * dt;
        y += vy * dt;
        if y < 0.0 {
            break;
        }
        traj.push((x, y));
    }
    traj
}

pub fn harmonic_oscillator(x0: f64, v0: f64, omega: f64, t: &[f64]) -> Vec<f64> {
    t.iter()
        .map(|&ti| x0 * (omega * ti).cos() + (v0 / omega) * (omega * ti).sin())
        .collect()
}

pub fn damped_oscillator(x0: f64, v0: f64, omega0: f64, gamma: f64, t: &[f64]) -> Vec<f64> {
    let omega_d = (omega0 * omega0 - gamma * gamma).max(0.0).sqrt();
    if omega_d < 1e-15 {
        // Critically damped
        t.iter()
            .map(|&ti| (x0 + (v0 + gamma * x0) * ti) * (-gamma * ti).exp())
            .collect()
    } else {
        let a = x0;
        let b = (v0 + gamma * x0) / omega_d;
        t.iter()
            .map(|&ti| (-gamma * ti).exp() * (a * (omega_d * ti).cos() + b * (omega_d * ti).sin()))
            .collect()
    }
}

pub fn pendulum(
    theta0: f64,
    omega0: f64,
    length: f64,
    g: f64,
    dt: f64,
    n_steps: usize,
) -> Vec<(f64, f64)> {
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

pub fn double_pendulum(
    th1: f64,
    th2: f64,
    w1: f64,
    w2: f64,
    m1: f64,
    m2: f64,
    l1: f64,
    l2: f64,
    g: f64,
    dt: f64,
    n_steps: usize,
) -> Vec<(f64, f64, f64, f64)> {
    let mut th1 = th1;
    let mut th2 = th2;
    let mut w1 = w1;
    let mut w2 = w2;
    let mut result = Vec::with_capacity(n_steps);
    for _ in 0..n_steps {
        result.push((th1, th2, w1, w2));
        let delta = th2 - th1;
        let den1 = (m1 + m2) * l1 - m2 * l1 * delta.cos() * delta.cos();
        let den2 = (l2 / l1) * den1;
        let a1 = (m2 * l1 * w1 * w1 * delta.sin() * delta.cos()
            + m2 * g * th2.sin() * delta.cos()
            + m2 * l2 * w2 * w2 * delta.sin()
            - (m1 + m2) * g * th1.sin())
            / den1;
        let a2 = (-m2 * l2 * w2 * w2 * delta.sin() * delta.cos()
            + (m1 + m2) * g * th1.sin() * delta.cos()
            - (m1 + m2) * l1 * w1 * w1 * delta.sin()
            - (m1 + m2) * g * th2.sin())
            / den2;
        w1 += a1 * dt;
        w2 += a2 * dt;
        th1 += w1 * dt;
        th2 += w2 * dt;
    }
    result
}

// ── N-body ──

pub fn nbody_step(pos: &mut [[f64; 3]], vel: &mut [[f64; 3]], masses: &[f64], dt: f64) {
    let n = pos.len();
    let mut acc = vec![[0.0f64; 3]; n];
    for i in 0..n {
        for j in 0..n {
            if i == j {
                continue;
            }
            let dx = [
                pos[j][0] - pos[i][0],
                pos[j][1] - pos[i][1],
                pos[j][2] - pos[i][2],
            ];
            let r2 = dx[0] * dx[0] + dx[1] * dx[1] + dx[2] * dx[2] + 1e-10;
            let r = r2.sqrt();
            let f = G_GRAV * masses[j] / (r2 * r);
            for k in 0..3 {
                acc[i][k] += f * dx[k];
            }
        }
    }
    for i in 0..n {
        for k in 0..3 {
            vel[i][k] += acc[i][k] * dt;
            pos[i][k] += vel[i][k] * dt;
        }
    }
}

// ── Electromagnetism ──

pub fn coulomb_force(q1: f64, q2: f64, r: f64) -> f64 {
    (1.0 / (4.0 * PI * EPSILON_0)) * q1 * q2 / (r * r)
}
pub fn electric_field(q: f64, r: f64) -> f64 {
    (1.0 / (4.0 * PI * EPSILON_0)) * q / (r * r)
}
pub fn magnetic_force(q: f64, v: f64, b: f64, theta: f64) -> f64 {
    q * v * b * theta.sin()
}

// ── Thermodynamics ──

pub fn ideal_gas_pressure(n: f64, t: f64, v: f64) -> f64 {
    n * K_BOLTZMANN * t / v
}
pub fn carnot_efficiency(t_hot: f64, t_cold: f64) -> f64 {
    1.0 - t_cold / t_hot
}
pub fn stefan_boltzmann_power(area: f64, temp: f64) -> f64 {
    STEFAN_BOLTZMANN * area * temp.powi(4)
}
pub fn planck_radiation(wavelength: f64, temperature: f64) -> f64 {
    let a = 2.0 * H_PLANCK * C_LIGHT * C_LIGHT / wavelength.powi(5);
    let b = (H_PLANCK * C_LIGHT / (wavelength * K_BOLTZMANN * temperature)).exp() - 1.0;
    a / b
}

// ── Relativity ──

pub fn lorentz_factor(v: f64) -> f64 {
    1.0 / (1.0 - (v / C_LIGHT).powi(2)).sqrt()
}
pub fn time_dilation(proper_time: f64, v: f64) -> f64 {
    proper_time * lorentz_factor(v)
}
pub fn length_contraction(proper_length: f64, v: f64) -> f64 {
    proper_length / lorentz_factor(v)
}
pub fn relativistic_energy(mass: f64, v: f64) -> f64 {
    lorentz_factor(v) * mass * C_LIGHT * C_LIGHT
}
pub fn mass_energy(mass: f64) -> f64 {
    mass * C_LIGHT * C_LIGHT
}

// ── Quantum ──

pub fn de_broglie_wavelength(mass: f64, velocity: f64) -> f64 {
    H_PLANCK / (mass * velocity)
}
pub fn photon_energy(frequency: f64) -> f64 {
    H_PLANCK * frequency
}
pub fn bohr_radius(n: u32) -> f64 {
    5.292e-11 * (n as f64).powi(2)
}
pub fn hydrogen_energy(n: u32) -> f64 {
    -13.6 * E_CHARGE / (n as f64).powi(2)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_lorentz() {
        assert!((lorentz_factor(0.0) - 1.0).abs() < 1e-10);
    }
    #[test]
    fn test_carnot() {
        assert!((carnot_efficiency(500.0, 300.0) - 0.4).abs() < 1e-10);
    }
}
