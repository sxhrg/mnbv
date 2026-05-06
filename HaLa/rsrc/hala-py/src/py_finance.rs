use pyo3::prelude::*;
use std::f64::consts::PI;

fn norm_cdf(x: f64) -> f64 {
    0.5 * (1.0 + erf_approx(x / std::f64::consts::SQRT_2))
}

fn erf_approx(x: f64) -> f64 {
    let a1 = 0.254829592;
    let a2 = -0.284496736;
    let a3 = 1.421413741;
    let a4 = -1.453152027;
    let a5 = 1.061405429;
    let p = 0.3275911;
    let sign = if x < 0.0 { -1.0 } else { 1.0 };
    let x = x.abs();
    let t = 1.0 / (1.0 + p * x);
    let y = 1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * (-x * x).exp();
    sign * y
}

fn norm_pdf(x: f64) -> f64 {
    (-0.5 * x * x).exp() / (2.0 * PI).sqrt()
}

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn black_scholes_call(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
        let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
        let d2 = d1 - sigma * t.sqrt();
        s * norm_cdf(d1) - k * (-r * t).exp() * norm_cdf(d2)
    }

    #[pyfn(m)]
    fn black_scholes_put(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
        let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
        let d2 = d1 - sigma * t.sqrt();
        k * (-r * t).exp() * norm_cdf(-d2) - s * norm_cdf(-d1)
    }

    #[pyfn(m)]
    fn delta_call(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
        let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
        norm_cdf(d1)
    }

    #[pyfn(m)]
    fn gamma_greek(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
        let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
        norm_pdf(d1) / (s * sigma * t.sqrt())
    }

    #[pyfn(m)]
    fn vega(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
        let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
        s * norm_pdf(d1) * t.sqrt()
    }

    #[pyfn(m)]
    fn sharpe_ratio(returns: Vec<f64>, risk_free: f64) -> f64 {
        let n = returns.len() as f64;
        let mean = returns.iter().sum::<f64>() / n;
        let std = (returns.iter().map(|r| (r - mean).powi(2)).sum::<f64>() / (n - 1.0)).sqrt();
        if std < 1e-15 { return 0.0; }
        (mean - risk_free) / std
    }

    #[pyfn(m)]
    fn max_drawdown(prices: Vec<f64>) -> f64 {
        let mut peak = prices[0];
        let mut max_dd = 0.0;
        for &p in &prices {
            if p > peak { peak = p; }
            let dd = (peak - p) / peak;
            if dd > max_dd { max_dd = dd; }
        }
        max_dd
    }

    #[pyfn(m)]
    fn npv(rate: f64, cashflows: Vec<f64>) -> f64 {
        cashflows.iter().enumerate()
            .map(|(i, &cf)| cf / (1.0 + rate).powi(i as i32))
            .sum()
    }

    Ok(())
}
