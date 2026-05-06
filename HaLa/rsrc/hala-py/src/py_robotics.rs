use pyo3::prelude::*;
use std::f64::consts::PI;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn rot_x(angle: f64) -> Vec<Vec<f64>> {
        let c = angle.cos();
        let s = angle.sin();
        vec![vec![1.0, 0.0, 0.0], vec![0.0, c, -s], vec![0.0, s, c]]
    }

    #[pyfn(m)]
    fn rot_y(angle: f64) -> Vec<Vec<f64>> {
        let c = angle.cos();
        let s = angle.sin();
        vec![vec![c, 0.0, s], vec![0.0, 1.0, 0.0], vec![-s, 0.0, c]]
    }

    #[pyfn(m)]
    fn rot_z(angle: f64) -> Vec<Vec<f64>> {
        let c = angle.cos();
        let s = angle.sin();
        vec![vec![c, -s, 0.0], vec![s, c, 0.0], vec![0.0, 0.0, 1.0]]
    }

    #[pyfn(m)]
    fn forward_kinematics(dh_params: Vec<(f64, f64, f64, f64)>, joint_angles: Vec<f64>) -> Vec<Vec<f64>> {
        // DH params: (a, alpha, d, theta_offset)
        let mut t = [[0.0f64; 4]; 4];
        for i in 0..4 { t[i][i] = 1.0; }

        for (i, &(a, alpha, d, theta_off)) in dh_params.iter().enumerate() {
            let theta = if i < joint_angles.len() { joint_angles[i] + theta_off } else { theta_off };
            let ct = theta.cos();
            let st = theta.sin();
            let ca = alpha.cos();
            let sa = alpha.sin();
            let dh = [
                [ct, -st * ca, st * sa, a * ct],
                [st, ct * ca, -ct * sa, a * st],
                [0.0, sa, ca, d],
                [0.0, 0.0, 0.0, 1.0],
            ];
            let mut result = [[0.0f64; 4]; 4];
            for r in 0..4 {
                for c in 0..4 {
                    for k in 0..4 {
                        result[r][c] += t[r][k] * dh[k][c];
                    }
                }
            }
            t = result;
        }
        t.iter().map(|row| row.to_vec()).collect()
    }

    #[pyfn(m)]
    fn quat_slerp(q1: (f64, f64, f64, f64), q2: (f64, f64, f64, f64), t: f64) -> (f64, f64, f64, f64) {
        let dot = q1.0 * q2.0 + q1.1 * q2.1 + q1.2 * q2.2 + q1.3 * q2.3;
        let (dot, q2) = if dot < 0.0 { (-dot, (-q2.0, -q2.1, -q2.2, -q2.3)) } else { (dot, q2) };
        if dot > 0.9995 {
            let w = q1.0 + t * (q2.0 - q1.0);
            let x = q1.1 + t * (q2.1 - q1.1);
            let y = q1.2 + t * (q2.2 - q1.2);
            let z = q1.3 + t * (q2.3 - q1.3);
            let norm = (w * w + x * x + y * y + z * z).sqrt();
            return (w / norm, x / norm, y / norm, z / norm);
        }
        let theta_0 = dot.acos();
        let theta = theta_0 * t;
        let sin_theta = theta.sin();
        let sin_theta_0 = theta_0.sin();
        let s1 = (theta_0 - theta).sin() / sin_theta_0;
        let s2 = sin_theta / sin_theta_0;
        (s1 * q1.0 + s2 * q2.0, s1 * q1.1 + s2 * q2.1, s1 * q1.2 + s2 * q2.2, s1 * q1.3 + s2 * q2.3)
    }

    Ok(())
}
