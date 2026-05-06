use pyo3::prelude::*;
use std::collections::HashMap;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn parse_expr(input: &str) -> PyResult<String> {
        // Parse and return string representation
        Ok(format!("Expr({})", input))
    }

    #[pyfn(m)]
    fn differentiate(expr: &str, var: &str) -> PyResult<String> {
        // Simple symbolic differentiation for common patterns
        let expr = expr.trim();
        if expr == var {
            return Ok("1".to_string());
        }
        if !expr.contains(var) {
            return Ok("0".to_string());
        }
        // x^n -> n*x^(n-1)
        if let Some(pos) = expr.find('^') {
            let base = expr[..pos].trim();
            let exp = expr[pos + 1..].trim();
            if base == var {
                if let Ok(n) = exp.parse::<f64>() {
                    if n == 2.0 {
                        return Ok(format!("2*{}", var));
                    }
                    return Ok(format!("{}*{}^{}", n, var, n - 1.0));
                }
            }
        }
        Ok(format!("d({})/d{}", expr, var))
    }

    #[pyfn(m)]
    fn eval_expr(expr: &str, vars: HashMap<String, f64>) -> PyResult<f64> {
        let expr = expr.trim();
        // Try parsing as number
        if let Ok(v) = expr.parse::<f64>() {
            return Ok(v);
        }
        // Try as variable
        if let Some(&v) = vars.get(expr) {
            return Ok(v);
        }
        Err(pyo3::exceptions::PyValueError::new_err(format!("Cannot evaluate: {}", expr)))
    }

    #[pyfn(m)]
    fn poly_eval(coeffs: Vec<f64>, x: f64) -> f64 {
        // coeffs = [a0, a1, ..., an], p(x) = a0 + a1*x + ... + an*x^n
        let mut result = 0.0;
        let mut xi = 1.0;
        for &c in &coeffs {
            result += c * xi;
            xi *= x;
        }
        result
    }

    #[pyfn(m)]
    fn poly_add(a: Vec<f64>, b: Vec<f64>) -> Vec<f64> {
        let n = a.len().max(b.len());
        let mut result = vec![0.0; n];
        for (i, &v) in a.iter().enumerate() { result[i] += v; }
        for (i, &v) in b.iter().enumerate() { result[i] += v; }
        result
    }

    #[pyfn(m)]
    fn poly_mul(a: Vec<f64>, b: Vec<f64>) -> Vec<f64> {
        if a.is_empty() || b.is_empty() { return Vec::new(); }
        let mut result = vec![0.0; a.len() + b.len() - 1];
        for (i, &ai) in a.iter().enumerate() {
            for (j, &bj) in b.iter().enumerate() {
                result[i + j] += ai * bj;
            }
        }
        result
    }

    #[pyfn(m)]
    fn poly_derivative(coeffs: Vec<f64>) -> Vec<f64> {
        if coeffs.len() <= 1 { return vec![0.0]; }
        coeffs.iter().enumerate().skip(1).map(|(i, &c)| c * i as f64).collect()
    }

    #[pyfn(m)]
    fn poly_integral(coeffs: Vec<f64>) -> Vec<f64> {
        let mut result = vec![0.0]; // constant of integration = 0
        for (i, &c) in coeffs.iter().enumerate() {
            result.push(c / (i + 1) as f64);
        }
        result
    }

    Ok(())
}
