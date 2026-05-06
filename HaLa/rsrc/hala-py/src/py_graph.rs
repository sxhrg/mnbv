use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<PyGraph>()?;
    Ok(())
}

#[pyclass]
struct PyGraph {
    n: usize,
    directed: bool,
    adj: Vec<Vec<(usize, f64)>>,
}

#[pymethods]
impl PyGraph {
    #[new]
    fn new(n: usize, directed: Option<bool>) -> Self {
        PyGraph { n, directed: directed.unwrap_or(false), adj: vec![Vec::new(); n] }
    }

    fn add_edge(&mut self, u: usize, v: usize, weight: Option<f64>) {
        let w = weight.unwrap_or(1.0);
        self.adj[u].push((v, w));
        if !self.directed { self.adj[v].push((u, w)); }
    }

    fn dijkstra(&self, src: usize) -> (Vec<f64>, Vec<Option<usize>>) {
        use std::collections::BinaryHeap;
        use std::cmp::Reverse;
        let mut dist = vec![f64::INFINITY; self.n];
        let mut prev = vec![None; self.n];
        dist[src] = 0.0;
        let mut heap = BinaryHeap::new();
        heap.push(Reverse((ordered_float(0.0), src)));
        while let Some(Reverse((d, u))) = heap.pop() {
            let du = f64::from_bits(d);
            if du > dist[u] { continue; }
            for &(v, w) in &self.adj[u] {
                let nd = du + w;
                if nd < dist[v] {
                    dist[v] = nd;
                    prev[v] = Some(u);
                    heap.push(Reverse((ordered_float(nd), v)));
                }
            }
        }
        (dist, prev)
    }

    fn bfs(&self, src: usize) -> Vec<usize> {
        use std::collections::VecDeque;
        let mut visited = vec![false; self.n];
        let mut order = Vec::new();
        let mut queue = VecDeque::new();
        visited[src] = true;
        queue.push_back(src);
        while let Some(u) = queue.pop_front() {
            order.push(u);
            for &(v, _) in &self.adj[u] {
                if !visited[v] { visited[v] = true; queue.push_back(v); }
            }
        }
        order
    }

    fn pagerank(&self, damping: Option<f64>, max_iter: Option<usize>) -> Vec<f64> {
        let d = damping.unwrap_or(0.85);
        let iters = max_iter.unwrap_or(100);
        let n = self.n as f64;
        let mut rank = vec![1.0 / n; self.n];
        for _ in 0..iters {
            let mut new_rank = vec![(1.0 - d) / n; self.n];
            for u in 0..self.n {
                let out_deg = self.adj[u].len();
                if out_deg > 0 {
                    let share = rank[u] / out_deg as f64;
                    for &(v, _) in &self.adj[u] { new_rank[v] += d * share; }
                }
            }
            rank = new_rank;
        }
        rank
    }
}

fn ordered_float(f: f64) -> u64 { f.to_bits() }
