//! HaLa Sparse — Sparse matrix formats and solvers

/// CSR (Compressed Sparse Row) format
#[derive(Clone, Debug)]
pub struct CsrMatrix {
    pub nrows: usize,
    pub ncols: usize,
    pub values: Vec<f64>,
    pub col_indices: Vec<usize>,
    pub row_ptrs: Vec<usize>,
}

/// COO (Coordinate) format
#[derive(Clone, Debug)]
pub struct CooMatrix {
    pub nrows: usize,
    pub ncols: usize,
    pub values: Vec<f64>,
    pub row_indices: Vec<usize>,
    pub col_indices: Vec<usize>,
}

impl CooMatrix {
    pub fn new(nrows: usize, ncols: usize) -> Self {
        CooMatrix { nrows, ncols, values: Vec::new(), row_indices: Vec::new(), col_indices: Vec::new() }
    }

    pub fn add(&mut self, row: usize, col: usize, val: f64) {
        self.row_indices.push(row);
        self.col_indices.push(col);
        self.values.push(val);
    }

    pub fn to_csr(&self) -> CsrMatrix {
        let nnz = self.values.len();
        let mut row_ptrs = vec![0usize; self.nrows + 1];
        for &r in &self.row_indices { row_ptrs[r + 1] += 1; }
        for i in 1..=self.nrows { row_ptrs[i] += row_ptrs[i - 1]; }

        let mut values = vec![0.0; nnz];
        let mut col_indices = vec![0usize; nnz];
        let mut offset = row_ptrs.clone();
        for i in 0..nnz {
            let r = self.row_indices[i];
            let pos = offset[r];
            values[pos] = self.values[i];
            col_indices[pos] = self.col_indices[i];
            offset[r] += 1;
        }
        CsrMatrix { nrows: self.nrows, ncols: self.ncols, values, col_indices, row_ptrs }
    }
}

impl CsrMatrix {
    pub fn new(nrows: usize, ncols: usize, values: Vec<f64>, col_indices: Vec<usize>, row_ptrs: Vec<usize>) -> Self {
        CsrMatrix { nrows, ncols, values, col_indices, row_ptrs }
    }

    pub fn nnz(&self) -> usize { self.values.len() }

    pub fn spmv(&self, x: &[f64]) -> Vec<f64> {
        let mut y = vec![0.0; self.nrows];
        for i in 0..self.nrows {
            for j in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                y[i] += self.values[j] * x[self.col_indices[j]];
            }
        }
        y
    }

    pub fn spmm(&self, other: &CsrMatrix) -> CsrMatrix {
        let mut coo = CooMatrix::new(self.nrows, other.ncols);
        for i in 0..self.nrows {
            for ja in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                let k = self.col_indices[ja];
                let va = self.values[ja];
                for jb in other.row_ptrs[k]..other.row_ptrs[k + 1] {
                    coo.add(i, other.col_indices[jb], va * other.values[jb]);
                }
            }
        }
        coo.to_csr()
    }

    pub fn transpose(&self) -> CsrMatrix {
        let mut coo = CooMatrix::new(self.ncols, self.nrows);
        for i in 0..self.nrows {
            for j in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                coo.add(self.col_indices[j], i, self.values[j]);
            }
        }
        coo.to_csr()
    }

    pub fn to_dense(&self) -> Vec<Vec<f64>> {
        let mut dense = vec![vec![0.0; self.ncols]; self.nrows];
        for i in 0..self.nrows {
            for j in self.row_ptrs[i]..self.row_ptrs[i + 1] {
                dense[i][self.col_indices[j]] = self.values[j];
            }
        }
        dense
    }

    pub fn from_dense(a: &[Vec<f64>]) -> Self {
        let nrows = a.len();
        let ncols = if nrows > 0 { a[0].len() } else { 0 };
        let mut values = Vec::new();
        let mut col_indices = Vec::new();
        let mut row_ptrs = vec![0usize];
        for row in a {
            for (j, &v) in row.iter().enumerate() {
                if v.abs() > 1e-15 {
                    values.push(v);
                    col_indices.push(j);
                }
            }
            row_ptrs.push(values.len());
        }
        CsrMatrix { nrows, ncols, values, col_indices, row_ptrs }
    }

    pub fn eye(n: usize) -> Self {
        let values: Vec<f64> = vec![1.0; n];
        let col_indices: Vec<usize> = (0..n).collect();
        let row_ptrs: Vec<usize> = (0..=n).collect();
        CsrMatrix { nrows: n, ncols: n, values, col_indices, row_ptrs }
    }
}

// ── Sparse CG solver ──

pub fn sparse_cg(a: &CsrMatrix, b: &[f64], tol: f64, max_iter: usize) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut x = vec![0.0; n];
    let mut r = b.to_vec();
    let mut p = r.clone();
    let mut rs_old: f64 = r.iter().map(|v| v * v).sum();

    for _ in 0..max_iter {
        let ap = a.spmv(&p);
        let pap: f64 = p.iter().zip(ap.iter()).map(|(a, b)| a * b).sum();
        if pap.abs() < 1e-30 { break; }
        let alpha = rs_old / pap;
        for i in 0..n { x[i] += alpha * p[i]; r[i] -= alpha * ap[i]; }
        let rs_new: f64 = r.iter().map(|v| v * v).sum();
        if rs_new.sqrt() < tol { return Ok(x); }
        let beta = rs_new / rs_old;
        for i in 0..n { p[i] = r[i] + beta * p[i]; }
        rs_old = rs_new;
    }
    Ok(x)
}

// ── BiCGSTAB ──

pub fn sparse_bicgstab(a: &CsrMatrix, b: &[f64], tol: f64, max_iter: usize) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut x = vec![0.0; n];
    let mut r = b.to_vec();
    let r0 = r.clone();
    let mut p = r.clone();
    let mut rho: f64 = r0.iter().zip(r.iter()).map(|(a, b)| a * b).sum();

    for _ in 0..max_iter {
        let ap = a.spmv(&p);
        let alpha_denom: f64 = r0.iter().zip(ap.iter()).map(|(a, b)| a * b).sum();
        if alpha_denom.abs() < 1e-30 { break; }
        let alpha = rho / alpha_denom;
        let s: Vec<f64> = (0..n).map(|i| r[i] - alpha * ap[i]).collect();
        let s_norm: f64 = s.iter().map(|v| v * v).sum::<f64>().sqrt();
        if s_norm < tol {
            for i in 0..n { x[i] += alpha * p[i]; }
            return Ok(x);
        }
        let as_ = a.spmv(&s);
        let omega_num: f64 = as_.iter().zip(s.iter()).map(|(a, b)| a * b).sum();
        let omega_den: f64 = as_.iter().map(|v| v * v).sum();
        let omega = omega_num / omega_den;
        for i in 0..n { x[i] += alpha * p[i] + omega * s[i]; }
        r = (0..n).map(|i| s[i] - omega * as_[i]).collect();
        let r_norm: f64 = r.iter().map(|v| v * v).sum::<f64>().sqrt();
        if r_norm < tol { return Ok(x); }
        let rho_new: f64 = r0.iter().zip(r.iter()).map(|(a, b)| a * b).sum();
        let beta = (rho_new / rho) * (alpha / omega);
        for i in 0..n { p[i] = r[i] + beta * (p[i] - omega * ap[i]); }
        rho = rho_new;
    }
    Ok(x)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_spmv() {
        let a = CsrMatrix::eye(3);
        let x = vec![1.0, 2.0, 3.0];
        let y = a.spmv(&x);
        assert_eq!(y, vec![1.0, 2.0, 3.0]);
    }

    #[test]
    fn test_coo_to_csr() {
        let mut coo = CooMatrix::new(2, 2);
        coo.add(0, 0, 1.0);
        coo.add(1, 1, 2.0);
        let csr = coo.to_csr();
        assert_eq!(csr.spmv(&[3.0, 4.0]), vec![3.0, 8.0]);
    }
}
