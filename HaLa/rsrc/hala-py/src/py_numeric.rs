use pyo3::prelude::*;
use numpy::{PyArray1, PyReadonlyArray1, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn interp1d<'py>(py: Python<'py>, x: Vec<f64>, y: Vec<f64>, x_new: Vec<f64>) -> Bound<'py, PyArray1<f64>> {
        let result: Vec<f64> = x_new.iter().map(|&xn| {
            if xn <= x[0] { return y[0]; }
            if xn >= *x.last().unwrap() { return *y.last().unwrap(); }
            let idx = x.partition_point(|&v| v < xn).saturating_sub(1);
            let t = (xn - x[idx]) / (x[idx + 1] - x[idx]);
            y[idx] + t * (y[idx + 1] - y[idx])
        }).collect();
        result.into_pyarray(py)
    }

    #[pyfn(m)]
    fn trapz(y: Vec<f64>, dx: f64) -> f64 {
        if y.len() < 2 { return 0.0; }
        let mut sum = 0.0;
        for i in 0..y.len() - 1 {
            sum += (y[i] + y[i + 1]) * dx / 2.0;
        }
        sum
    }

    #[pyfn(m)]
    fn simps(y: Vec<f64>, dx: f64) -> f64 {
        let n = y.len();
        if n < 3 { return if n == 2 { (y[0] + y[1]) * dx / 2.0 } else { 0.0 }; }
        let mut sum = y[0] + y[n - 1];
        for i in 1..n - 1 {
            sum += if i % 2 == 0 { 2.0 * y[i] } else { 4.0 * y[i] };
        }
        sum * dx / 3.0
    }

    #[pyfn(m)]
    fn diff_central(x: Vec<f64>, y: Vec<f64>) -> Vec<f64> {
        let n = x.len();
        if n < 2 { return Vec::new(); }
        let mut dy = vec![0.0; n];
        dy[0] = (y[1] - y[0]) / (x[1] - x[0]);
        dy[n - 1] = (y[n - 1] - y[n - 2]) / (x[n - 1] - x[n - 2]);
        for i in 1..n - 1 {
            dy[i] = (y[i + 1] - y[i - 1]) / (x[i + 1] - x[i - 1]);
        }
        dy
    }

    #[pyfn(m)]
    fn heat_equation_1d(u0: Vec<f64>, alpha: f64, dx: f64, dt: f64, n_steps: usize) -> Vec<Vec<f64>> {
        let n = u0.len();
        let r = alpha * dt / (dx * dx);
        let mut u = u0;
        let mut result = vec![u.clone()];
        for _ in 0..n_steps {
            let mut u_new = u.clone();
            for i in 1..n - 1 {
                u_new[i] = u[i] + r * (u[i + 1] - 2.0 * u[i] + u[i - 1]);
            }
            u = u_new;
            result.push(u.clone());
        }
        result
    }

    #[pyfn(m)]
    fn laplace_2d(nx: usize, ny: usize, tol: f64, max_iter: usize) -> Vec<Vec<f64>> {
        let mut u = vec![vec![0.0; ny]; nx];
        // Set boundary: top = 1.0
        for j in 0..ny { u[0][j] = 1.0; }
        for _ in 0..max_iter {
            let mut max_diff = 0.0f64;
            for i in 1..nx - 1 {
                for j in 1..ny - 1 {
                    let new_val = 0.25 * (u[i + 1][j] + u[i - 1][j] + u[i][j + 1] + u[i][j - 1]);
                    let diff = (new_val - u[i][j]).abs();
                    if diff > max_diff { max_diff = diff; }
                    u[i][j] = new_val;
                }
            }
            if max_diff < tol { break; }
        }
        u
    }

    #[pyfn(m)]
    fn fft(x_re: Vec<f64>, x_im: Vec<f64>) -> (Vec<f64>, Vec<f64>) {
        let n = x_re.len();
        if n <= 1 { return (x_re, x_im); }
        // Radix-2 FFT (requires power of 2)
        let mut re = x_re;
        let mut im = x_im;
        // Bit-reversal permutation
        let mut j = 0usize;
        for i in 0..n {
            if i < j { re.swap(i, j); im.swap(i, j); }
            let mut m = n >> 1;
            while m >= 1 && j >= m { j -= m; m >>= 1; }
            j += m;
        }
        // Butterfly
        let mut len = 2;
        while len <= n {
            let half = len / 2;
            let angle = -2.0 * std::f64::consts::PI / len as f64;
            let wn_re = angle.cos();
            let wn_im = angle.sin();
            let mut i = 0;
            while i < n {
                let mut w_re = 1.0;
                let mut w_im = 0.0;
                for k in 0..half {
                    let u_re = re[i + k];
                    let u_im = im[i + k];
                    let v_re = re[i + k + half] * w_re - im[i + k + half] * w_im;
                    let v_im = re[i + k + half] * w_im + im[i + k + half] * w_re;
                    re[i + k] = u_re + v_re;
                    im[i + k] = u_im + v_im;
                    re[i + k + half] = u_re - v_re;
                    im[i + k + half] = u_im - v_im;
                    let new_w_re = w_re * wn_re - w_im * wn_im;
                    let new_w_im = w_re * wn_im + w_im * wn_re;
                    w_re = new_w_re;
                    w_im = new_w_im;
                }
                i += len;
            }
            len <<= 1;
        }
        (re, im)
    }

    Ok(())
}
