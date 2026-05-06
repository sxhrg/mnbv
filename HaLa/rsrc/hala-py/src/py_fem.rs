use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyTruss>()?;
    Ok(())
}

#[pyclass]
struct PyTruss {
    nodes: Vec<(f64, f64)>,
    elements: Vec<(usize, usize, f64, f64)>, // (n1, n2, E, A)
    forces: Vec<(usize, usize, f64)>,         // (node, dof, value)
    fixed: Vec<(usize, usize)>,               // (node, dof)
}

#[pymethods]
impl PyTruss {
    #[new]
    fn new() -> Self {
        PyTruss { nodes: Vec::new(), elements: Vec::new(), forces: Vec::new(), fixed: Vec::new() }
    }

    fn add_node(&mut self, x: f64, y: f64) -> usize {
        let id = self.nodes.len();
        self.nodes.push((x, y));
        id
    }

    fn add_element(&mut self, n1: usize, n2: usize, e: f64, a: f64) {
        self.elements.push((n1, n2, e, a));
    }

    fn add_force(&mut self, node: usize, dof: usize, value: f64) {
        self.forces.push((node, dof, value));
    }

    fn fix(&mut self, node: usize, dof: usize) {
        self.fixed.push((node, dof));
    }

    fn solve(&self) -> PyResult<(Vec<f64>, Vec<f64>)> {
        let ndof = self.nodes.len() * 2;
        let mut k_global = vec![vec![0.0; ndof]; ndof];
        let mut f_global = vec![0.0; ndof];

        // Assemble
        for &(n1, n2, e, a) in &self.elements {
            let (x1, y1) = self.nodes[n1];
            let (x2, y2) = self.nodes[n2];
            let dx = x2 - x1;
            let dy = y2 - y1;
            let l = (dx * dx + dy * dy).sqrt();
            let c = dx / l;
            let s = dy / l;
            let k = e * a / l;
            let ke = [
                [c * c, c * s, -c * c, -c * s],
                [c * s, s * s, -c * s, -s * s],
                [-c * c, -c * s, c * c, c * s],
                [-c * s, -s * s, c * s, s * s],
            ];
            let dofs = [n1 * 2, n1 * 2 + 1, n2 * 2, n2 * 2 + 1];
            for i in 0..4 {
                for j in 0..4 {
                    k_global[dofs[i]][dofs[j]] += k * ke[i][j];
                }
            }
        }

        // Apply forces
        for &(node, dof, val) in &self.forces {
            f_global[node * 2 + dof] = val;
        }

        // Apply BCs (penalty method)
        let penalty = 1e20;
        for &(node, dof) in &self.fixed {
            let idx = node * 2 + dof;
            k_global[idx][idx] += penalty;
        }

        // Solve Ku = F (Gaussian elimination)
        let mut aug: Vec<Vec<f64>> = k_global.iter().enumerate().map(|(i, row)| {
            let mut r = row.clone();
            r.push(f_global[i]);
            r
        }).collect();
        let n = ndof;
        for col in 0..n {
            let max_row = (col..n).max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap()).unwrap();
            aug.swap(col, max_row);
            if aug[col][col].abs() < 1e-30 {
                return Err(pyo3::exceptions::PyValueError::new_err("Singular stiffness matrix"));
            }
            for row in (col + 1)..n {
                let factor = aug[row][col] / aug[col][col];
                for j in col..=n { aug[row][j] -= factor * aug[col][j]; }
            }
        }
        let mut u = vec![0.0; n];
        for i in (0..n).rev() {
            u[i] = aug[i][n];
            for j in (i + 1)..n { u[i] -= aug[i][j] * u[j]; }
            u[i] /= aug[i][i];
        }

        // Compute member forces
        let mut member_forces = Vec::new();
        for &(n1, n2, e, a) in &self.elements {
            let (x1, y1) = self.nodes[n1];
            let (x2, y2) = self.nodes[n2];
            let dx = x2 - x1;
            let dy = y2 - y1;
            let l = (dx * dx + dy * dy).sqrt();
            let c = dx / l;
            let s = dy / l;
            let du = (u[n2 * 2] - u[n1 * 2]) * c + (u[n2 * 2 + 1] - u[n1 * 2 + 1]) * s;
            member_forces.push(e * a / l * du);
        }

        Ok((u, member_forces))
    }
}
