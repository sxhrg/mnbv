//! HaLa Deep Learning — Tensors, autograd, layers, optimizers

use std::f64::consts::PI;

// ── Tensor ──

#[derive(Clone, Debug)]
pub struct Tensor {
    pub data: Vec<f64>,
    pub shape: Vec<usize>,
    pub grad: Option<Vec<f64>>,
    pub requires_grad: bool,
}

impl Tensor {
    pub fn new(data: Vec<f64>, shape: Vec<usize>) -> Self {
        Tensor { data, shape, grad: None, requires_grad: false }
    }
    pub fn zeros(shape: &[usize]) -> Self {
        let size: usize = shape.iter().product();
        Tensor { data: vec![0.0; size], shape: shape.to_vec(), grad: None, requires_grad: false }
    }
    pub fn ones(shape: &[usize]) -> Self {
        let size: usize = shape.iter().product();
        Tensor { data: vec![1.0; size], shape: shape.to_vec(), grad: None, requires_grad: false }
    }
    pub fn randn(shape: &[usize], seed: u64) -> Self {
        let size: usize = shape.iter().product();
        let mut rng_state = seed.wrapping_add(1);
        let mut rng = || -> f64 { rng_state ^= rng_state << 13; rng_state ^= rng_state >> 7; rng_state ^= rng_state << 17; (rng_state >> 11) as f64 / (1u64 << 53) as f64 };
        let data: Vec<f64> = (0..size).map(|_| {
            let u1 = rng().max(1e-15); let u2 = rng();
            (-2.0 * u1.ln()).sqrt() * (2.0 * PI * u2).cos()
        }).collect();
        Tensor { data, shape: shape.to_vec(), grad: None, requires_grad: false }
    }
    pub fn with_grad(mut self) -> Self { self.requires_grad = true; self.grad = Some(vec![0.0; self.data.len()]); self }
    pub fn size(&self) -> usize { self.data.len() }

    pub fn add(&self, other: &Tensor) -> Tensor {
        let data: Vec<f64> = self.data.iter().zip(other.data.iter()).map(|(a, b)| a + b).collect();
        Tensor::new(data, self.shape.clone())
    }
    pub fn mul_elem(&self, other: &Tensor) -> Tensor {
        let data: Vec<f64> = self.data.iter().zip(other.data.iter()).map(|(a, b)| a * b).collect();
        Tensor::new(data, self.shape.clone())
    }
    pub fn scale(&self, s: f64) -> Tensor {
        Tensor::new(self.data.iter().map(|x| x * s).collect(), self.shape.clone())
    }
    pub fn matmul(&self, other: &Tensor) -> Tensor {
        let m = self.shape[0]; let k = self.shape[1]; let n = other.shape[1];
        let mut data = vec![0.0; m * n];
        for i in 0..m { for j in 0..n { for p in 0..k { data[i * n + j] += self.data[i * k + p] * other.data[p * n + j]; } } }
        Tensor::new(data, vec![m, n])
    }
    pub fn relu(&self) -> Tensor {
        Tensor::new(self.data.iter().map(|&x| x.max(0.0)).collect(), self.shape.clone())
    }
    pub fn sigmoid(&self) -> Tensor {
        Tensor::new(self.data.iter().map(|&x| 1.0 / (1.0 + (-x).exp())).collect(), self.shape.clone())
    }
    pub fn tanh_act(&self) -> Tensor {
        Tensor::new(self.data.iter().map(|&x| x.tanh()).collect(), self.shape.clone())
    }
    pub fn softmax(&self) -> Tensor {
        let max = self.data.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
        let exps: Vec<f64> = self.data.iter().map(|x| (x - max).exp()).collect();
        let sum: f64 = exps.iter().sum();
        Tensor::new(exps.iter().map(|x| x / sum).collect(), self.shape.clone())
    }
    pub fn sum(&self) -> f64 { self.data.iter().sum() }
    pub fn mean(&self) -> f64 { self.sum() / self.data.len() as f64 }
}

// ── Linear layer ──

pub struct Linear { pub weight: Tensor, pub bias: Tensor }
impl Linear {
    pub fn new(in_f: usize, out_f: usize, seed: u64) -> Self {
        let scale = (2.0 / in_f as f64).sqrt();
        let w = Tensor::randn(&[in_f, out_f], seed).scale(scale).with_grad();
        let b = Tensor::zeros(&[out_f]).with_grad();
        Linear { weight: w, bias: b }
    }
    pub fn forward(&self, x: &Tensor) -> Tensor {
        let out = x.matmul(&self.weight);
        let m = out.shape[0]; let n = out.shape[1];
        let mut data = out.data;
        for i in 0..m { for j in 0..n { data[i * n + j] += self.bias.data[j]; } }
        Tensor::new(data, vec![m, n])
    }
}

// ── Loss functions ──

pub fn mse_loss(pred: &Tensor, target: &Tensor) -> f64 {
    pred.data.iter().zip(target.data.iter()).map(|(a, b)| (a - b).powi(2)).sum::<f64>() / pred.data.len() as f64
}

pub fn cross_entropy_loss(logits: &Tensor, targets: &[usize]) -> f64 {
    let n = targets.len();
    let c = logits.data.len() / n;
    let mut loss = 0.0;
    for i in 0..n {
        let row = &logits.data[i * c..(i + 1) * c];
        let max = row.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
        let exps: Vec<f64> = row.iter().map(|x| (x - max).exp()).collect();
        let sum: f64 = exps.iter().sum();
        loss -= (exps[targets[i]] / sum).ln();
    }
    loss / n as f64
}

// ── SGD optimizer ──

pub struct SGD { pub lr: f64, pub momentum: f64, velocities: Vec<Vec<f64>> }
impl SGD {
    pub fn new(lr: f64, momentum: f64) -> Self { SGD { lr, momentum, velocities: Vec::new() } }
    pub fn step(&mut self, params: &mut [&mut Tensor], grads: &[Vec<f64>]) {
        if self.velocities.is_empty() { self.velocities = grads.iter().map(|g| vec![0.0; g.len()]).collect(); }
        for (i, (param, grad)) in params.iter_mut().zip(grads.iter()).enumerate() {
            for j in 0..param.data.len() {
                self.velocities[i][j] = self.momentum * self.velocities[i][j] + grad[j];
                param.data[j] -= self.lr * self.velocities[i][j];
            }
        }
    }
}

// ── Adam optimizer ──

pub struct Adam { pub lr: f64, pub beta1: f64, pub beta2: f64, pub eps: f64, m: Vec<Vec<f64>>, v: Vec<Vec<f64>>, t: usize }
impl Adam {
    pub fn new(lr: f64) -> Self { Adam { lr, beta1: 0.9, beta2: 0.999, eps: 1e-8, m: Vec::new(), v: Vec::new(), t: 0 } }
    pub fn step(&mut self, params: &mut [&mut Tensor], grads: &[Vec<f64>]) {
        if self.m.is_empty() {
            self.m = grads.iter().map(|g| vec![0.0; g.len()]).collect();
            self.v = grads.iter().map(|g| vec![0.0; g.len()]).collect();
        }
        self.t += 1;
        let bc1 = 1.0 - self.beta1.powi(self.t as i32);
        let bc2 = 1.0 - self.beta2.powi(self.t as i32);
        for (i, (param, grad)) in params.iter_mut().zip(grads.iter()).enumerate() {
            for j in 0..param.data.len() {
                self.m[i][j] = self.beta1 * self.m[i][j] + (1.0 - self.beta1) * grad[j];
                self.v[i][j] = self.beta2 * self.v[i][j] + (1.0 - self.beta2) * grad[j] * grad[j];
                let m_hat = self.m[i][j] / bc1;
                let v_hat = self.v[i][j] / bc2;
                param.data[j] -= self.lr * m_hat / (v_hat.sqrt() + self.eps);
            }
        }
    }
}

// ── Numerical gradient (for testing/simple training) ──

pub fn numerical_gradient<F: Fn(&[f64]) -> f64>(f: &F, params: &[f64], eps: f64) -> Vec<f64> {
    let mut grad = vec![0.0; params.len()];
    let mut p = params.to_vec();
    for i in 0..params.len() {
        p[i] = params[i] + eps;
        let fp = f(&p);
        p[i] = params[i] - eps;
        let fm = f(&p);
        grad[i] = (fp - fm) / (2.0 * eps);
        p[i] = params[i];
    }
    grad
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_tensor_matmul() {
        let a = Tensor::new(vec![1.0, 2.0, 3.0, 4.0], vec![2, 2]);
        let b = Tensor::new(vec![5.0, 6.0, 7.0, 8.0], vec![2, 2]);
        let c = a.matmul(&b);
        assert_eq!(c.data, vec![19.0, 22.0, 43.0, 50.0]);
    }
    #[test]
    fn test_linear() {
        let layer = Linear::new(3, 2, 42);
        let x = Tensor::ones(&[1, 3]);
        let out = layer.forward(&x);
        assert_eq!(out.shape, vec![1, 2]);
    }
}
