/**
 * graph_algorithms.cpp - Graph algorithms for sparse matrices
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>
#include <queue>
#include <set>

extern "C" {

/* ── Graph Coloring (Greedy) ────────────────────────────────────── */
hala_array_t* hala_sparse_graph_coloring(const hala_sparse_t* A) {
    if (!A) return NULL;

    int64_t n = A->nrows;
    std::vector<int64_t> colors(n, -1);
    std::vector<std::set<int64_t>> neighbor_colors(n);

    for (int64_t i = 0; i < n; i++) {
        // Find colors used by neighbors
        std::set<int64_t> used_colors;
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);

        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (j != i && colors[j] >= 0) {
                used_colors.insert(colors[j]);
            }
        }

        // Find smallest available color
        int64_t color = 0;
        while (used_colors.count(color)) color++;
        colors[i] = color;
    }

    int64_t shape[] = { n };
    return hala_array_from_data(colors.data(), 1, shape, HALA_F64);
}

/* ── Cuthill-McKee Reordering ───────────────────────────────────── */
hala_array_t* hala_sparse_cuthill_mckee(const hala_sparse_t* A, int32_t reverse) {
    if (!A) return NULL;

    int64_t n = A->nrows;
    std::vector<int64_t> perm(n);
    std::vector<bool> visited(n, false);
    std::vector<int64_t> degree(n);

    // Compute degrees
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        degree[i] = end - start;
    }

    // Find starting node (minimum degree)
    int64_t start_node = 0;
    int64_t min_degree = degree[0];
    for (int64_t i = 1; i < n; i++) {
        if (degree[i] < min_degree) {
            min_degree = degree[i];
            start_node = i;
        }
    }

    // BFS with degree-based ordering
    std::queue<int64_t> q;
    q.push(start_node);
    visited[start_node] = true;
    int64_t idx = 0;

    while (!q.empty()) {
        int64_t u = q.front();
        q.pop();
        perm[idx++] = u;

        // Get neighbors and sort by degree
        std::vector<std::pair<int64_t, int64_t>> neighbors;
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, u);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, u + 1);

        for (int64_t k = start; k < end; k++) {
            int64_t v = (int64_t)hala_array_get_f64(A->indices, k);
            if (!visited[v]) {
                neighbors.push_back({degree[v], v});
                visited[v] = true;
            }
        }

        std::sort(neighbors.begin(), neighbors.end());
        for (const auto& [deg, v] : neighbors) {
            q.push(v);
        }
    }

    // Handle disconnected components
    for (int64_t i = 0; i < n; i++) {
        if (!visited[i]) {
            perm[idx++] = i;
        }
    }

    // Reverse if requested (RCM)
    if (reverse) {
        std::reverse(perm.begin(), perm.end());
    }

    int64_t shape[] = { n };
    return hala_array_from_data(perm.data(), 1, shape, HALA_F64);
}

/* ── Minimum Degree Ordering ────────────────────────────────────── */
hala_array_t* hala_sparse_minimum_degree(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;
    std::vector<int64_t> perm(n);
    std::vector<bool> eliminated(n, false);
    std::vector<std::set<int64_t>> adj(n);

    // Build adjacency lists
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (i != j) {
                adj[i].insert(j);
                adj[j].insert(i);
            }
        }
    }

    // Minimum degree elimination
    for (int64_t step = 0; step < n; step++) {
        // Find node with minimum degree
        int64_t min_node = -1;
        int64_t min_deg = n + 1;

        for (int64_t i = 0; i < n; i++) {
            if (!eliminated[i]) {
                int64_t deg = adj[i].size();
                if (deg < min_deg) {
                    min_deg = deg;
                    min_node = i;
                }
            }
        }

        if (min_node == -1) break;

        perm[step] = min_node;
        eliminated[min_node] = true;

        // Update adjacency (add edges between neighbors)
        std::vector<int64_t> neighbors(adj[min_node].begin(), adj[min_node].end());
        for (size_t i = 0; i < neighbors.size(); i++) {
            for (size_t j = i + 1; j < neighbors.size(); j++) {
                int64_t u = neighbors[i];
                int64_t v = neighbors[j];
                if (!eliminated[u] && !eliminated[v]) {
                    adj[u].insert(v);
                    adj[v].insert(u);
                }
            }
        }

        // Remove eliminated node from all adjacency lists
        for (int64_t neighbor : neighbors) {
            adj[neighbor].erase(min_node);
        }
        adj[min_node].clear();
    }

    int64_t shape[] = { n };
    return hala_array_from_data(perm.data(), 1, shape, HALA_F64);
}

/* ── Graph Partitioning (Simple Bisection) ──────────────────────── */
hala_sparse_partition_t* hala_sparse_graph_partition(const hala_sparse_t* A, int32_t nparts) {
    if (!A || nparts <= 0) return NULL;

    int64_t n = A->nrows;
    std::vector<int64_t> part(n);

    if (nparts == 1) {
        for (int64_t i = 0; i < n; i++) part[i] = 0;
    } else {
        // Simple recursive bisection
        std::vector<std::vector<int64_t>> partitions(nparts);
        std::queue<std::pair<std::vector<int64_t>, int32_t>> work_queue;

        std::vector<int64_t> initial(n);
        for (int64_t i = 0; i < n; i++) initial[i] = i;
        work_queue.push({initial, 0});

        int32_t current_part = 0;

        while (!work_queue.empty() && current_part < nparts) {
            auto [nodes, depth] = work_queue.front();
            work_queue.pop();

            if (nodes.empty()) continue;

            if (current_part >= nparts - 1 || nodes.size() <= 1) {
                // Assign to current partition
                for (int64_t node : nodes) {
                    part[node] = current_part;
                }
                current_part++;
            } else {
                // Bisect using BFS from random node
                int64_t start = nodes[0];
                std::vector<bool> visited(n, false);
                std::queue<int64_t> q;
                q.push(start);
                visited[start] = true;

                std::vector<int64_t> part0, part1;
                int64_t count = 0;
                int64_t target = nodes.size() / 2;

                while (!q.empty() && count < target) {
                    int64_t u = q.front();
                    q.pop();
                    part0.push_back(u);
                    count++;

                    int64_t s = (int64_t)hala_array_get_f64(A->indptr, u);
                    int64_t e = (int64_t)hala_array_get_f64(A->indptr, u + 1);
                    for (int64_t k = s; k < e; k++) {
                        int64_t v = (int64_t)hala_array_get_f64(A->indices, k);
                        if (!visited[v]) {
                            visited[v] = true;
                            q.push(v);
                        }
                    }
                }

                for (int64_t node : nodes) {
                    if (!visited[node]) part1.push_back(node);
                }

                work_queue.push({part0, depth + 1});
                work_queue.push({part1, depth + 1});
            }
        }
    }

    hala_sparse_partition_t* partition = (hala_sparse_partition_t*)hala_calloc(1, sizeof(hala_sparse_partition_t));
    if (!partition) return NULL;

    int64_t shape[] = { n };
    partition->part = hala_array_from_data(part.data(), 1, shape, HALA_F64);
    partition->nparts = nparts;
    partition->n = n;

    return partition;
}

void hala_sparse_partition_free(hala_sparse_partition_t* partition) {
    if (!partition) return;
    if (partition->part) hala_array_decref(partition->part);
    hala_free(partition);
}

/* ── Bandwidth Computation ──────────────────────────────────────── */
int64_t hala_sparse_bandwidth(const hala_sparse_t* A) {
    if (!A) return -1;

    int64_t bandwidth = 0;
    for (int64_t i = 0; i < A->nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            int64_t dist = (i > j) ? (i - j) : (j - i);
            if (dist > bandwidth) bandwidth = dist;
        }
    }
    return bandwidth;
}

/* ── Apply Permutation ──────────────────────────────────────────── */
hala_sparse_t* hala_sparse_permute(const hala_sparse_t* A, const hala_array_t* perm) {
    if (!A || !perm || perm->size != A->nrows) return NULL;

    int64_t n = A->nrows;
    std::vector<int64_t> inv_perm(n);
    for (int64_t i = 0; i < n; i++) {
        int64_t p = (int64_t)hala_array_get_f64(perm, i);
        inv_perm[p] = i;
    }

    // Build permuted matrix
    std::vector<std::vector<std::pair<int64_t, double>>> rows(n);
    for (int64_t i = 0; i < n; i++) {
        int64_t old_i = (int64_t)hala_array_get_f64(perm, i);
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, old_i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, old_i + 1);

        for (int64_t k = start; k < end; k++) {
            int64_t old_j = (int64_t)hala_array_get_f64(A->indices, k);
            int64_t new_j = inv_perm[old_j];
            double val = hala_array_get_f64(A->data, k);
            rows[i].push_back({new_j, val});
        }
        std::sort(rows[i].begin(), rows[i].end());
    }

    // Convert to CSR
    std::vector<double> data;
    std::vector<int64_t> indices, indptr(n + 1);
    indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        for (const auto& [j, val] : rows[i]) {
            data.push_back(val);
            indices.push_back(j);
        }
        indptr[i + 1] = data.size();
    }

    int64_t shape_data[] = { (int64_t)data.size() };
    int64_t shape_ptr[] = { n + 1 };

    hala_array_t* data_arr = hala_array_from_data(data.data(), 1, shape_data, HALA_F64);
    hala_array_t* indices_arr = hala_array_from_data(indices.data(), 1, shape_data, HALA_F64);
    hala_array_t* indptr_arr = hala_array_from_data(indptr.data(), 1, shape_ptr, HALA_F64);

    hala_sparse_t* result = hala_sparse_csr(data_arr, indices_arr, indptr_arr, A->nrows, A->ncols);
    hala_array_decref(data_arr);
    hala_array_decref(indices_arr);
    hala_array_decref(indptr_arr);

    return result;
}

} /* extern "C" */
