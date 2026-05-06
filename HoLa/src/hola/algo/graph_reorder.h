// hola/algo/graph_reorder.h - Graph-based matrix reordering and bandwidth reduction
// 专题12: 图重排序与带宽压缩
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/dense_matrix.h"
#include "hola/algo/sparse_matrix.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// Forward declarations
template <typename T> struct Reordering;
template <typename T> struct AutoReorder;

// ============================================================================
// Graph utilities for reordering
// ============================================================================

namespace graph_detail {

// Build symmetric adjacency list from sparse matrix
template <typename T>
std::vector<std::vector<i64>> build_adjacency(const UnifiedSparseMatrix<T>& A) {
    i64 n = A.rows();
    std::vector<std::vector<i64>> adj(static_cast<size_t>(n));

    auto csr = A.to_csr();
    const auto& row_ptr = csr.outer_ptr();
    const auto& col_idx = csr.inner_idx();

    for (i64 i = 0; i < n; ++i) {
        i64 start = row_ptr[static_cast<size_t>(i)];
        i64 end = row_ptr[static_cast<size_t>(i + 1)];
        for (i64 k = start; k < end; ++k) {
            i64 j = col_idx[static_cast<size_t>(k)];
            if (j != i) {
                adj[static_cast<size_t>(i)].push_back(j);
                adj[static_cast<size_t>(j)].push_back(i);
            }
        }
    }

    for (i64 i = 0; i < n; ++i) {
        auto& a = adj[static_cast<size_t>(i)];
        std::sort(a.begin(), a.end());
        a.erase(std::unique(a.begin(), a.end()), a.end());
    }
    return adj;
}

// BFS from a starting node, returns level sets (single component)
inline std::vector<std::vector<i64>> bfs_levels(
    const std::vector<std::vector<i64>>& adj, i64 start) {
    i64 n = static_cast<i64>(adj.size());
    std::vector<std::vector<i64>> levels;
    std::vector<bool> visited(static_cast<size_t>(n), false);
    std::queue<i64> q;
    q.push(start);
    visited[static_cast<size_t>(start)] = true;
    while (!q.empty()) {
        std::vector<i64> level;
        i64 lsz = static_cast<i64>(q.size());
        for (i64 i = 0; i < lsz; ++i) {
            i64 node = q.front(); q.pop();
            level.push_back(node);
            for (i64 nb : adj[static_cast<size_t>(node)]) {
                if (!visited[static_cast<size_t>(nb)]) {
                    visited[static_cast<size_t>(nb)] = true;
                    q.push(nb);
                }
            }
        }
        levels.push_back(std::move(level));
    }
    return levels;
}

// BFS returning distance array from start (-1 for unreachable)
inline std::vector<i64> bfs_distances(
    const std::vector<std::vector<i64>>& adj, i64 start) {
    i64 n = static_cast<i64>(adj.size());
    std::vector<i64> dist(static_cast<size_t>(n), -1);
    std::queue<i64> q;
    q.push(start);
    dist[static_cast<size_t>(start)] = 0;
    while (!q.empty()) {
        i64 node = q.front(); q.pop();
        for (i64 nb : adj[static_cast<size_t>(node)]) {
            if (dist[static_cast<size_t>(nb)] < 0) {
                dist[static_cast<size_t>(nb)] = dist[static_cast<size_t>(node)] + 1;
                q.push(nb);
            }
        }
    }
    return dist;
}

// Find pseudo-peripheral node (at least 2 BFS rounds)
inline i64 pseudo_peripheral_node(const std::vector<std::vector<i64>>& adj) {
    i64 n = static_cast<i64>(adj.size());
    if (n == 0) return 0;
    i64 start = 0;
    for (i64 i = 0; i < n; ++i) {
        if (!adj[static_cast<size_t>(i)].empty()) { start = i; break; }
    }
    i64 best_ecc = -1;
    i64 best_node = start;
    for (i32 round = 0; round < 10; ++round) {
        auto levels = bfs_levels(adj, best_node);
        i64 ecc = static_cast<i64>(levels.size()) - 1;
        if (round >= 2 && ecc <= best_ecc) break;
        best_ecc = ecc;
        if (levels.empty()) break;
        const auto& last = levels.back();
        i64 min_deg = std::numeric_limits<i64>::max();
        i64 cand = last[0];
        for (i64 nd : last) {
            i64 d = static_cast<i64>(adj[static_cast<size_t>(nd)].size());
            if (d < min_deg) { min_deg = d; cand = nd; }
        }
        best_node = cand;
    }
    return best_node;
}

// Compute degree of each node
inline std::vector<i64> degrees(const std::vector<std::vector<i64>>& adj) {
    i64 n = static_cast<i64>(adj.size());
    std::vector<i64> deg(static_cast<size_t>(n));
    for (i64 i = 0; i < n; ++i)
        deg[static_cast<size_t>(i)] = static_cast<i64>(adj[static_cast<size_t>(i)].size());
    return deg;
}

// Graph Laplacian: L = D - A
template <typename T>
DenseMatrix<T> laplacian_matrix(const std::vector<std::vector<i64>>& adj, i64 n) {
    DenseMatrix<T> L = DenseMatrix<T>::zeros(n, n);
    for (i64 i = 0; i < n; ++i) {
        i64 deg = static_cast<i64>(adj[static_cast<size_t>(i)].size());
        L(i, i) = static_cast<T>(deg);
        for (i64 j : adj[static_cast<size_t>(i)]) L(i, j) = T(-1);
    }
    return L;
}

// Vertex separator via BFS-based bisection within a partition
inline std::vector<i64> vertex_separator(
    const std::vector<std::vector<i64>>& adj,
    const std::vector<i64>& partition) {
    if (partition.size() <= 1) return {};
    i64 total_n = static_cast<i64>(adj.size());
    std::vector<bool> in_part(static_cast<size_t>(total_n), false);
    for (i64 v : partition) in_part[static_cast<size_t>(v)] = true;
    i64 start = partition[0];
    for (i64 v : partition) {
        if (!adj[static_cast<size_t>(v)].empty()) { start = v; break; }
    }
    std::vector<i64> dist(static_cast<size_t>(total_n), -1);
    std::queue<i64> q;
    q.push(start);
    dist[static_cast<size_t>(start)] = 0;
    i64 max_dist = 0;
    while (!q.empty()) {
        i64 node = q.front(); q.pop();
        for (i64 nb : adj[static_cast<size_t>(node)]) {
            if (in_part[static_cast<size_t>(nb)] && dist[static_cast<size_t>(nb)] < 0) {
                dist[static_cast<size_t>(nb)] = dist[static_cast<size_t>(node)] + 1;
                if (dist[static_cast<size_t>(nb)] > max_dist)
                    max_dist = dist[static_cast<size_t>(nb)];
                q.push(nb);
            }
        }
    }
    i64 mid = max_dist / 2;
    std::vector<i64> sep;
    for (i64 v : partition) {
        if (dist[static_cast<size_t>(v)] == mid) sep.push_back(v);
    }
    return sep;
}

// Find all connected components
inline std::vector<std::vector<i64>> connected_components(
    const std::vector<std::vector<i64>>& adj) {
    i64 n = static_cast<i64>(adj.size());
    std::vector<bool> visited(static_cast<size_t>(n), false);
    std::vector<std::vector<i64>> comps;
    for (i64 i = 0; i < n; ++i) {
        if (visited[static_cast<size_t>(i)]) continue;
        std::vector<i64> comp;
        std::queue<i64> q;
        q.push(i);
        visited[static_cast<size_t>(i)] = true;
        while (!q.empty()) {
            i64 node = q.front(); q.pop();
            comp.push_back(node);
            for (i64 nb : adj[static_cast<size_t>(node)]) {
                if (!visited[static_cast<size_t>(nb)]) {
                    visited[static_cast<size_t>(nb)] = true;
                    q.push(nb);
                }
            }
        }
        comps.push_back(std::move(comp));
    }
    return comps;
}

} // namespace graph_detail

// ============================================================================
// BandwidthAnalysis - analyze matrix bandwidth
// ============================================================================

template <typename T>
struct BandwidthAnalysis {
    i64 lower_bandwidth = 0;   // max(i-j) where a[i][j] != 0
    i64 upper_bandwidth = 0;   // max(j-i) where a[i][j] != 0
    i64 bandwidth = 1;         // lower + upper + 1
    i64 envelope_size = 0;     // sum of row envelopes
    i64 profile = 0;           // sum of (diagonal - first_nonzero_col_in_row)
    f64 avg_bandwidth = 0.0;   // average row bandwidth

    static BandwidthAnalysis compute(const UnifiedSparseMatrix<T>& A) {
        BandwidthAnalysis result;
        i64 n = A.rows();
        if (n == 0) return result;

        auto csr = A.to_csr();
        const auto& row_ptr = csr.outer_ptr();
        const auto& col_idx = csr.inner_idx();

        i64 max_lower = 0, max_upper = 0;
        i64 envelope = 0, prof = 0;
        f64 bw_sum = 0.0;
        i64 nonempty_rows = 0;

        for (i64 i = 0; i < n; ++i) {
            i64 start = row_ptr[static_cast<size_t>(i)];
            i64 end = row_ptr[static_cast<size_t>(i + 1)];
            if (start == end) continue;
            nonempty_rows++;

            i64 min_col = A.cols(), max_col = -1;
            for (i64 k = start; k < end; ++k) {
                i64 j = col_idx[static_cast<size_t>(k)];
                if (j < min_col) min_col = j;
                if (j > max_col) max_col = j;
                i64 lower = i - j;
                i64 upper = j - i;
                if (lower > max_lower) max_lower = lower;
                if (upper > max_upper) max_upper = upper;
            }
            if (min_col <= i) {
                envelope += (i - min_col + 1);
                prof += (i - min_col);
            }
            bw_sum += static_cast<f64>(max_col - min_col + 1);
        }

        result.lower_bandwidth = max_lower;
        result.upper_bandwidth = max_upper;
        result.bandwidth = max_lower + max_upper + 1;
        result.envelope_size = envelope;
        result.profile = prof;
        result.avg_bandwidth = (nonempty_rows > 0)
            ? bw_sum / static_cast<f64>(nonempty_rows) : 0.0;
        return result;
    }

    static BandwidthAnalysis compute_dense(const DenseMatrix<T>& A) {
        auto S = UnifiedSparseMatrix<T>::from_dense(A);
        return compute(S);
    }

    std::string describe() const {
        std::ostringstream os;
        os << "BandwidthAnalysis: bandwidth=" << bandwidth
           << " (lower=" << lower_bandwidth << ", upper=" << upper_bandwidth << ")"
           << " envelope=" << envelope_size
           << " profile=" << profile
           << " avg_bw=" << avg_bandwidth;
        return os.str();
    }

    static std::string compare(const BandwidthAnalysis& before,
                               const BandwidthAnalysis& after) {
        std::ostringstream os;
        os << "Bandwidth: " << before.bandwidth << " -> " << after.bandwidth;
        if (before.bandwidth > 0) {
            f64 r = 100.0 * (1.0 - static_cast<f64>(after.bandwidth)
                                  / static_cast<f64>(before.bandwidth));
            os << " (" << r << "% reduction)";
        }
        os << "\nProfile: " << before.profile << " -> " << after.profile;
        if (before.profile > 0) {
            f64 r = 100.0 * (1.0 - static_cast<f64>(after.profile)
                                  / static_cast<f64>(before.profile));
            os << " (" << r << "% reduction)";
        }
        os << "\nEnvelope: " << before.envelope_size << " -> " << after.envelope_size;
        if (before.envelope_size > 0) {
            f64 r = 100.0 * (1.0 - static_cast<f64>(after.envelope_size)
                                  / static_cast<f64>(before.envelope_size));
            os << " (" << r << "% reduction)";
        }
        return os.str();
    }
};

// ============================================================================
// Reordering - permutation and reordering algorithms
// ============================================================================

template <typename T>
struct Reordering {
    std::vector<i64> perm;       // new_index = perm[old_index]
    std::vector<i64> inv_perm;   // old_index = inv_perm[new_index]
    i64 n = 0;
    std::string method;

    // ---- Cuthill-McKee ordering ----
    static Result<Reordering> cuthill_mckee(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) {
            Reordering r;
            r.n = 0;
            r.method = "cuthill_mckee";
            return r;
        }

        auto adj = graph_detail::build_adjacency(A);
        auto deg = graph_detail::degrees(adj);
        auto comps = graph_detail::connected_components(adj);

        std::vector<i64> order;
        order.reserve(static_cast<size_t>(n));
        std::vector<bool> visited(static_cast<size_t>(n), false);

        for (const auto& comp : comps) {
            if (comp.empty()) continue;

            // Build sub-adjacency for pseudo-peripheral search
            // Find pseudo-peripheral node within this component
            i64 start_node = comp[0];
            {
                // Use BFS within full adj but restricted to component
                i64 best_ecc = -1;
                i64 best = comp[0];
                // Pick minimum degree node as initial candidate
                i64 min_d = std::numeric_limits<i64>::max();
                for (i64 v : comp) {
                    if (deg[static_cast<size_t>(v)] < min_d) {
                        min_d = deg[static_cast<size_t>(v)];
                        best = v;
                    }
                }
                for (i32 round = 0; round < 10; ++round) {
                    auto levels = graph_detail::bfs_levels(adj, best);
                    i64 ecc = static_cast<i64>(levels.size()) - 1;
                    if (round >= 2 && ecc <= best_ecc) break;
                    best_ecc = ecc;
                    if (levels.empty()) break;
                    const auto& last = levels.back();
                    i64 md = std::numeric_limits<i64>::max();
                    i64 cand = last[0];
                    for (i64 nd : last) {
                        if (deg[static_cast<size_t>(nd)] < md) {
                            md = deg[static_cast<size_t>(nd)];
                            cand = nd;
                        }
                    }
                    best = cand;
                }
                start_node = best;
            }

            // BFS with degree-sorted neighbors (Cuthill-McKee)
            std::queue<i64> q;
            q.push(start_node);
            visited[static_cast<size_t>(start_node)] = true;
            order.push_back(start_node);

            while (!q.empty()) {
                i64 node = q.front(); q.pop();
                // Collect unvisited neighbors, sort by ascending degree
                std::vector<i64> neighbors;
                for (i64 nb : adj[static_cast<size_t>(node)]) {
                    if (!visited[static_cast<size_t>(nb)]) {
                        neighbors.push_back(nb);
                    }
                }
                std::sort(neighbors.begin(), neighbors.end(),
                    [&deg](i64 a, i64 b) { return deg[static_cast<size_t>(a)] < deg[static_cast<size_t>(b)]; });
                for (i64 nb : neighbors) {
                    if (!visited[static_cast<size_t>(nb)]) {
                        visited[static_cast<size_t>(nb)] = true;
                        q.push(nb);
                        order.push_back(nb);
                    }
                }
            }
        }

        // Build permutation: perm[old] = new
        Reordering r;
        r.n = n;
        r.method = "cuthill_mckee";
        r.perm.resize(static_cast<size_t>(n));
        r.inv_perm.resize(static_cast<size_t>(n));
        for (i64 new_idx = 0; new_idx < n; ++new_idx) {
            i64 old_idx = order[static_cast<size_t>(new_idx)];
            r.perm[static_cast<size_t>(old_idx)] = new_idx;
            r.inv_perm[static_cast<size_t>(new_idx)] = old_idx;
        }
        return r;
    }

    // ---- Reverse Cuthill-McKee ----
    static Result<Reordering> reverse_cuthill_mckee(const UnifiedSparseMatrix<T>& A) {
        auto cm_result = cuthill_mckee(A);
        if (!cm_result.ok()) return cm_result.error();
        auto r = std::move(cm_result).value();
        i64 n = r.n;

        // Reverse the permutation
        for (i64 i = 0; i < n / 2; ++i) {
            i64 j = n - 1 - i;
            std::swap(r.inv_perm[static_cast<size_t>(i)],
                      r.inv_perm[static_cast<size_t>(j)]);
        }
        // Rebuild perm from inv_perm
        for (i64 new_idx = 0; new_idx < n; ++new_idx) {
            i64 old_idx = r.inv_perm[static_cast<size_t>(new_idx)];
            r.perm[static_cast<size_t>(old_idx)] = new_idx;
        }
        r.method = "reverse_cuthill_mckee";
        return r;
    }

    // ---- King's algorithm ----
    static Result<Reordering> king(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) {
            Reordering r;
            r.n = 0;
            r.method = "king";
            return r;
        }

        auto adj = graph_detail::build_adjacency(A);
        auto deg = graph_detail::degrees(adj);
        auto comps = graph_detail::connected_components(adj);

        std::vector<i64> order;
        order.reserve(static_cast<size_t>(n));
        std::vector<bool> numbered(static_cast<size_t>(n), false);
        // Track the "active set" - numbered nodes that still have unnumbered neighbors
        std::vector<i64> active_indices(static_cast<size_t>(n), -1);

        for (const auto& comp : comps) {
            if (comp.empty()) continue;

            // Start from pseudo-peripheral node
            i64 start_node = comp[0];
            {
                i64 min_d = std::numeric_limits<i64>::max();
                for (i64 v : comp) {
                    if (deg[static_cast<size_t>(v)] < min_d) {
                        min_d = deg[static_cast<size_t>(v)];
                        start_node = v;
                    }
                }
                start_node = graph_detail::pseudo_peripheral_node(adj);
                // Ensure start_node is in this component
                bool in_comp = false;
                for (i64 v : comp) {
                    if (v == start_node) { in_comp = true; break; }
                }
                if (!in_comp) start_node = comp[0];
            }

            numbered[static_cast<size_t>(start_node)] = true;
            order.push_back(start_node);

            while (true) {
                // Find the next node to number: among unnumbered neighbors of
                // numbered nodes, pick the one that minimizes the maximum
                // index difference with its already-numbered neighbors
                i64 best_node = -1;
                i64 best_cost = std::numeric_limits<i64>::max();

                for (i64 idx = 0; idx < static_cast<i64>(order.size()); ++idx) {
                    i64 v = order[static_cast<size_t>(idx)];
                    for (i64 nb : adj[static_cast<size_t>(v)]) {
                        if (numbered[static_cast<size_t>(nb)]) continue;

                        // Compute cost: max index difference with numbered neighbors
                        i64 max_diff = 0;
                        i64 current_new_idx = static_cast<i64>(order.size());
                        for (i64 nb2 : adj[static_cast<size_t>(nb)]) {
                            if (numbered[static_cast<size_t>(nb2)]) {
                                // Find the new index of nb2
                                for (i64 k = 0; k < static_cast<i64>(order.size()); ++k) {
                                    if (order[static_cast<size_t>(k)] == nb2) {
                                        i64 diff = current_new_idx - k;
                                        if (diff > max_diff) max_diff = diff;
                                        break;
                                    }
                                }
                            }
                        }
                        if (max_diff < best_cost ||
                            (max_diff == best_cost && deg[static_cast<size_t>(nb)] <
                             (best_node >= 0 ? deg[static_cast<size_t>(best_node)] : std::numeric_limits<i64>::max()))) {
                            best_cost = max_diff;
                            best_node = nb;
                        }
                    }
                }

                if (best_node < 0) break;
                numbered[static_cast<size_t>(best_node)] = true;
                order.push_back(best_node);
            }
        }

        Reordering r;
        r.n = n;
        r.method = "king";
        r.perm.resize(static_cast<size_t>(n));
        r.inv_perm.resize(static_cast<size_t>(n));
        for (i64 new_idx = 0; new_idx < n; ++new_idx) {
            i64 old_idx = order[static_cast<size_t>(new_idx)];
            r.perm[static_cast<size_t>(old_idx)] = new_idx;
            r.inv_perm[static_cast<size_t>(new_idx)] = old_idx;
        }
        return r;
    }

    // ---- Sloan's algorithm ----
    static Result<Reordering> sloan(const UnifiedSparseMatrix<T>& A,
                                     f64 weight1 = 1.0, f64 weight2 = 2.0) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) {
            Reordering r;
            r.n = 0;
            r.method = "sloan";
            return r;
        }

        auto adj = graph_detail::build_adjacency(A);
        auto deg = graph_detail::degrees(adj);
        auto comps = graph_detail::connected_components(adj);

        std::vector<i64> order;
        order.reserve(static_cast<size_t>(n));

        // Status: 0=inactive, 1=preactive, 2=active
        std::vector<i32> status(static_cast<size_t>(n), 0);
        std::vector<bool> numbered(static_cast<size_t>(n), false);

        for (const auto& comp : comps) {
            if (comp.empty()) continue;

            // Find start and end nodes via pseudo-peripheral pair
            i64 start_node = comp[0];
            for (i64 v : comp) {
                if (deg[static_cast<size_t>(v)] < deg[static_cast<size_t>(start_node)])
                    start_node = v;
            }

            // BFS from start to find end node (farthest)
            auto dist_from_start = graph_detail::bfs_distances(adj, start_node);
            i64 end_node = start_node;
            i64 max_d = 0;
            for (i64 v : comp) {
                if (dist_from_start[static_cast<size_t>(v)] > max_d) {
                    max_d = dist_from_start[static_cast<size_t>(v)];
                    end_node = v;
                }
            }

            // BFS from end node to get distances
            auto dist_to_end = graph_detail::bfs_distances(adj, end_node);

            // Initialize priorities
            std::vector<f64> priority(static_cast<size_t>(n), 0.0);
            for (i64 v : comp) {
                // current_degree starts as the actual degree
                priority[static_cast<size_t>(v)] =
                    -weight1 * static_cast<f64>(deg[static_cast<size_t>(v)])
                    + weight2 * static_cast<f64>(dist_to_end[static_cast<size_t>(v)]);
            }

            // Make start node preactive
            status[static_cast<size_t>(start_node)] = 1;

            i64 comp_count = 0;
            i64 comp_size = static_cast<i64>(comp.size());

            while (comp_count < comp_size) {
                // Find highest priority preactive or active node
                i64 best = -1;
                f64 best_pri = -std::numeric_limits<f64>::max();
                for (i64 v : comp) {
                    if (!numbered[static_cast<size_t>(v)] &&
                        (status[static_cast<size_t>(v)] == 1 || status[static_cast<size_t>(v)] == 2)) {
                        if (priority[static_cast<size_t>(v)] > best_pri) {
                            best_pri = priority[static_cast<size_t>(v)];
                            best = v;
                        }
                    }
                }

                if (best < 0) {
                    // All remaining are inactive; pick highest priority inactive
                    for (i64 v : comp) {
                        if (!numbered[static_cast<size_t>(v)]) {
                            if (priority[static_cast<size_t>(v)] > best_pri || best < 0) {
                                best_pri = priority[static_cast<size_t>(v)];
                                best = v;
                            }
                        }
                    }
                }
                if (best < 0) break;

                // Number this node
                numbered[static_cast<size_t>(best)] = true;
                order.push_back(best);
                comp_count++;

                // Update neighbors
                for (i64 nb : adj[static_cast<size_t>(best)]) {
                    if (numbered[static_cast<size_t>(nb)]) continue;

                    // Increase priority (losing a neighbor = lower current degree)
                    priority[static_cast<size_t>(nb)] += weight1;

                    if (status[static_cast<size_t>(nb)] == 0) {
                        // Inactive -> preactive
                        status[static_cast<size_t>(nb)] = 1;
                        // Also update neighbors of nb
                        for (i64 nb2 : adj[static_cast<size_t>(nb)]) {
                            if (!numbered[static_cast<size_t>(nb2)]) {
                                priority[static_cast<size_t>(nb2)] += weight1;
                                if (status[static_cast<size_t>(nb2)] == 0)
                                    status[static_cast<size_t>(nb2)] = 1;
                            }
                        }
                    }

                    // Preactive -> active if it has a numbered neighbor (which it does now)
                    if (status[static_cast<size_t>(nb)] == 1)
                        status[static_cast<size_t>(nb)] = 2;
                }
            }
        }

        Reordering r;
        r.n = n;
        r.method = "sloan";
        r.perm.resize(static_cast<size_t>(n));
        r.inv_perm.resize(static_cast<size_t>(n));
        for (i64 new_idx = 0; new_idx < n; ++new_idx) {
            i64 old_idx = order[static_cast<size_t>(new_idx)];
            r.perm[static_cast<size_t>(old_idx)] = new_idx;
            r.inv_perm[static_cast<size_t>(new_idx)] = old_idx;
        }
        return r;
    }

    // ---- Nested dissection ----
    static Result<Reordering> nested_dissection(const UnifiedSparseMatrix<T>& A,
                                                 i64 min_partition = 32) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) {
            Reordering r; r.n = 0; r.method = "nested_dissection"; return r;
        }

        auto adj = graph_detail::build_adjacency(A);

        struct NDNode {
            std::vector<i64> nodes;
            std::vector<i64> separator;
            i64 left = -1, right = -1;
            bool is_leaf = false;
        };
        std::vector<NDNode> tree;
        tree.push_back(NDNode{});
        tree[0].nodes.resize(static_cast<size_t>(n));
        std::iota(tree[0].nodes.begin(), tree[0].nodes.end(), i64(0));

        std::vector<i64> build_stk;
        build_stk.push_back(0);

        while (!build_stk.empty()) {
            i64 idx = build_stk.back(); build_stk.pop_back();
            auto& nd = tree[static_cast<size_t>(idx)];
            i64 sz = static_cast<i64>(nd.nodes.size());

            if (sz <= min_partition) { nd.is_leaf = true; continue; }

            auto sep = graph_detail::vertex_separator(adj, nd.nodes);
            if (sep.empty()) { nd.is_leaf = true; continue; }
            nd.separator = sep;

            std::vector<bool> is_sep(static_cast<size_t>(n), false);
            for (i64 v : sep) is_sep[static_cast<size_t>(v)] = true;
            std::vector<bool> in_part(static_cast<size_t>(n), false);
            for (i64 v : nd.nodes) in_part[static_cast<size_t>(v)] = true;

            std::vector<i64> remaining;
            for (i64 v : nd.nodes)
                if (!is_sep[static_cast<size_t>(v)]) remaining.push_back(v);

            if (remaining.empty()) { nd.is_leaf = true; nd.separator.clear(); continue; }

            // BFS to find connected components among remaining
            std::vector<bool> vis(static_cast<size_t>(n), false);
            std::vector<std::vector<i64>> parts;
            for (i64 v : remaining) {
                if (vis[static_cast<size_t>(v)]) continue;
                std::vector<i64> part;
                std::queue<i64> q; q.push(v);
                vis[static_cast<size_t>(v)] = true;
                while (!q.empty()) {
                    i64 u = q.front(); q.pop();
                    part.push_back(u);
                    for (i64 nb : adj[static_cast<size_t>(u)]) {
                        if (!vis[static_cast<size_t>(nb)] &&
                            in_part[static_cast<size_t>(nb)] &&
                            !is_sep[static_cast<size_t>(nb)]) {
                            vis[static_cast<size_t>(nb)] = true;
                            q.push(nb);
                        }
                    }
                }
                parts.push_back(std::move(part));
            }

            if (parts.size() < 2) { nd.is_leaf = true; nd.separator.clear(); continue; }

            std::vector<i64> left_nodes, right_nodes;
            i64 half = static_cast<i64>(remaining.size()) / 2;
            i64 cnt = 0;
            for (const auto& p : parts) {
                if (cnt < half)
                    for (i64 v : p) left_nodes.push_back(v);
                else
                    for (i64 v : p) right_nodes.push_back(v);
                cnt += static_cast<i64>(p.size());
            }

            if (left_nodes.empty() || right_nodes.empty()) {
                nd.is_leaf = true; nd.separator.clear(); continue;
            }

            i64 li = static_cast<i64>(tree.size());
            tree.push_back(NDNode{}); tree.back().nodes = std::move(left_nodes);
            i64 ri = static_cast<i64>(tree.size());
            tree.push_back(NDNode{}); tree.back().nodes = std::move(right_nodes);
            tree[static_cast<size_t>(idx)].left = li;
            tree[static_cast<size_t>(idx)].right = ri;
            build_stk.push_back(li);
            build_stk.push_back(ri);
        }

        // Post-order traversal: leaves first, separators last
        std::vector<i64> order;
        order.reserve(static_cast<size_t>(n));
        auto deg = graph_detail::degrees(adj);

        struct DFS { i64 idx; bool done; };
        std::vector<DFS> dfs;
        dfs.push_back({0, false});
        while (!dfs.empty()) {
            auto& f = dfs.back();
            auto& nd = tree[static_cast<size_t>(f.idx)];
            if (nd.is_leaf || f.done) {
                if (nd.is_leaf) {
                    auto nodes = nd.nodes;
                    std::sort(nodes.begin(), nodes.end(), [&deg](i64 a, i64 b) {
                        return deg[static_cast<size_t>(a)] < deg[static_cast<size_t>(b)];
                    });
                    for (i64 v : nodes) order.push_back(v);
                }
                for (i64 v : nd.separator) order.push_back(v);
                dfs.pop_back();
            } else {
                f.done = true;
                if (nd.left >= 0) dfs.push_back({nd.left, false});
                if (nd.right >= 0) dfs.push_back({nd.right, false});
            }
        }

        // Ensure completeness
        std::vector<bool> in_order(static_cast<size_t>(n), false);
        for (i64 v : order) in_order[static_cast<size_t>(v)] = true;
        for (i64 i = 0; i < n; ++i)
            if (!in_order[static_cast<size_t>(i)]) order.push_back(i);

        Reordering r;
        r.n = n; r.method = "nested_dissection";
        r.perm.resize(static_cast<size_t>(n));
        r.inv_perm.resize(static_cast<size_t>(n));
        for (i64 ni = 0; ni < n; ++ni) {
            i64 oi = order[static_cast<size_t>(ni)];
            r.perm[static_cast<size_t>(oi)] = ni;
            r.inv_perm[static_cast<size_t>(ni)] = oi;
        }
        return r;
    }

    // ---- Spectral ordering (Fiedler vector based) ----
    static Result<Reordering> spectral(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) { Reordering r; r.n = 0; r.method = "spectral"; return r; }
        if (n == 1) {
            Reordering r; r.n = 1; r.method = "spectral";
            r.perm = {0}; r.inv_perm = {0}; return r;
        }

        auto adj = graph_detail::build_adjacency(A);

        // L*x multiplication (graph Laplacian)
        auto Lmul = [&adj, n](const std::vector<T>& x) -> std::vector<T> {
            std::vector<T> y(static_cast<size_t>(n), T(0));
            for (i64 i = 0; i < n; ++i) {
                T dv = static_cast<T>(adj[static_cast<size_t>(i)].size());
                y[static_cast<size_t>(i)] = dv * x[static_cast<size_t>(i)];
                for (i64 j : adj[static_cast<size_t>(i)])
                    y[static_cast<size_t>(i)] -= x[static_cast<size_t>(j)];
            }
            return y;
        };
        auto vec_dot = [](const std::vector<T>& a, const std::vector<T>& b) -> T {
            T s = T(0);
            for (size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
            return s;
        };
        auto vec_normalize = [&vec_dot](std::vector<T>& x) {
            T nm = std::sqrt(vec_dot(x, x));
            if (nm > std::numeric_limits<T>::min()) {
                T inv = T(1) / nm;
                for (auto& val : x) val *= inv;
            }
        };
        auto deflate_constant = [n](std::vector<T>& x) {
            T mean = T(0);
            for (const auto& val : x) mean += val;
            mean /= static_cast<T>(n);
            for (auto& val : x) val -= mean;
        };

        // Step 1: estimate max eigenvalue via power iteration
        std::vector<T> v(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i)
            v[static_cast<size_t>(i)] = static_cast<T>(
                std::sin(static_cast<f64>(i + 1) * 1.23456789) + 0.5);
        vec_normalize(v);

        T max_eig = T(1);
        for (i32 iter = 0; iter < 50; ++iter) {
            auto w = Lmul(v);
            max_eig = vec_dot(v, w);
            v = w;
            vec_normalize(v);
        }
        if (max_eig < T(1)) max_eig = T(1);

        // Step 2: power iteration on (max_eig*I - L) with constant-vector deflation
        // The largest eigenvector of (max_eig*I - L) orthogonal to constant vector
        // is the Fiedler vector.
        for (i64 i = 0; i < n; ++i)
            v[static_cast<size_t>(i)] = static_cast<T>(
                std::sin(static_cast<f64>(i + 1) * 2.71828)
                + 0.3 * std::cos(static_cast<f64>(i) * 0.7));
        deflate_constant(v);
        vec_normalize(v);

        for (i32 iter = 0; iter < 200; ++iter) {
            auto Lv = Lmul(v);
            std::vector<T> w(static_cast<size_t>(n));
            for (i64 i = 0; i < n; ++i)
                w[static_cast<size_t>(i)] = max_eig * v[static_cast<size_t>(i)]
                                           - Lv[static_cast<size_t>(i)];
            deflate_constant(w);
            vec_normalize(w);
            v = w;
        }

        // Sort nodes by Fiedler vector values
        std::vector<i64> sorted(static_cast<size_t>(n));
        std::iota(sorted.begin(), sorted.end(), i64(0));
        std::sort(sorted.begin(), sorted.end(), [&v](i64 a, i64 b) {
            return v[static_cast<size_t>(a)] < v[static_cast<size_t>(b)];
        });

        Reordering r;
        r.n = n; r.method = "spectral";
        r.perm.resize(static_cast<size_t>(n));
        r.inv_perm.resize(static_cast<size_t>(n));
        for (i64 ni = 0; ni < n; ++ni) {
            i64 oi = sorted[static_cast<size_t>(ni)];
            r.perm[static_cast<size_t>(oi)] = ni;
            r.inv_perm[static_cast<size_t>(ni)] = oi;
        }
        return r;
    }

    // ---- Apply reordering to sparse matrix: P*A*P^T ----
    UnifiedSparseMatrix<T> apply(const UnifiedSparseMatrix<T>& A) const {
        auto csr = A.to_csr();
        const auto& row_ptr = csr.outer_ptr();
        const auto& col_idx = csr.inner_idx();
        const auto& vals = csr.values();

        std::vector<i64> nr, nc;
        std::vector<T> nv;
        nr.reserve(static_cast<size_t>(A.nnz()));
        nc.reserve(static_cast<size_t>(A.nnz()));
        nv.reserve(static_cast<size_t>(A.nnz()));

        for (i64 i = 0; i < A.rows(); ++i) {
            i64 s = row_ptr[static_cast<size_t>(i)];
            i64 e = row_ptr[static_cast<size_t>(i + 1)];
            i64 ni = perm[static_cast<size_t>(i)];
            for (i64 k = s; k < e; ++k) {
                i64 j = col_idx[static_cast<size_t>(k)];
                i64 nj = perm[static_cast<size_t>(j)];
                nr.push_back(ni);
                nc.push_back(nj);
                nv.push_back(vals[static_cast<size_t>(k)]);
            }
        }
        return UnifiedSparseMatrix<T>::from_triplets(
            A.rows(), A.cols(), nr, nc, nv, A.format());
    }

    // ---- Apply reordering to dense matrix: P*A*P^T ----
    DenseMatrix<T> apply_dense(const DenseMatrix<T>& A) const {
        i64 rows = A.rows(), cols = A.cols();
        DenseMatrix<T> result(rows, cols);
        for (i64 i = 0; i < rows; ++i) {
            i64 ni = perm[static_cast<size_t>(i)];
            for (i64 j = 0; j < cols; ++j) {
                i64 nj = (j < n) ? perm[static_cast<size_t>(j)] : j;
                result(ni, nj) = A(i, j);
            }
        }
        return result;
    }

    // ---- Apply to right-hand side vector: P*b ----
    DenseMatrix<T> apply_rhs(const DenseMatrix<T>& b) const {
        DenseMatrix<T> result(b.rows(), b.cols());
        for (i64 i = 0; i < b.rows(); ++i) {
            i64 ni = perm[static_cast<size_t>(i)];
            for (i64 j = 0; j < b.cols(); ++j)
                result(ni, j) = b(i, j);
        }
        return result;
    }

    // ---- Undo reordering on solution: P^T * x ----
    DenseMatrix<T> undo_rhs(const DenseMatrix<T>& x) const {
        DenseMatrix<T> result(x.rows(), x.cols());
        for (i64 i = 0; i < x.rows(); ++i) {
            i64 oi = inv_perm[static_cast<size_t>(i)];
            for (i64 j = 0; j < x.cols(); ++j)
                result(oi, j) = x(i, j);
        }
        return result;
    }

    // ---- Compose two reorderings: apply other after this ----
    Reordering compose(const Reordering& other) const {
        Reordering result;
        result.n = n;
        result.method = method + "+" + other.method;
        result.perm.resize(static_cast<size_t>(n));
        result.inv_perm.resize(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i)
            result.perm[static_cast<size_t>(i)] =
                other.perm[static_cast<size_t>(perm[static_cast<size_t>(i)])];
        for (i64 i = 0; i < n; ++i)
            result.inv_perm[static_cast<size_t>(result.perm[static_cast<size_t>(i)])] = i;
        return result;
    }

    // ---- Inverse reordering ----
    Reordering inverse() const {
        Reordering result;
        result.n = n;
        result.method = "inv(" + method + ")";
        result.perm = inv_perm;
        result.inv_perm = perm;
        return result;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "Reordering[" << method << "] n=" << n;
        return os.str();
    }
};

// ============================================================================
// AutoReorder - automatic best ordering selection
// ============================================================================

template <typename T>
struct AutoReorder {
    // Try multiple orderings and pick the best one
    static Result<Reordering<T>> best_ordering(
        const UnifiedSparseMatrix<T>& A,
        bool minimize_bandwidth = true,
        i64 max_candidates = 3) {

        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        if (n == 0) {
            Reordering<T> r; r.n = 0; r.method = "auto(none)"; return r;
        }

        struct Candidate {
            Reordering<T> reorder;
            BandwidthAnalysis<T> analysis;
        };
        std::vector<Candidate> candidates;

        // Always try RCM
        auto rcm = Reordering<T>::reverse_cuthill_mckee(A);
        if (rcm.ok()) {
            auto reordered = rcm.value().apply(A);
            candidates.push_back({std::move(rcm).value(),
                                  BandwidthAnalysis<T>::compute(reordered)});
        }

        if (max_candidates >= 2) {
            auto sl = Reordering<T>::sloan(A);
            if (sl.ok()) {
                auto reordered = sl.value().apply(A);
                candidates.push_back({std::move(sl).value(),
                                      BandwidthAnalysis<T>::compute(reordered)});
            }
        }

        if (max_candidates >= 3 && n <= 2000) {
            auto sp = Reordering<T>::spectral(A);
            if (sp.ok()) {
                auto reordered = sp.value().apply(A);
                candidates.push_back({std::move(sp).value(),
                                      BandwidthAnalysis<T>::compute(reordered)});
            }
        }

        if (candidates.empty())
            return Status::internal("All reordering methods failed", "graph_reorder");

        size_t best = 0;
        for (size_t i = 1; i < candidates.size(); ++i) {
            bool better = minimize_bandwidth
                ? candidates[i].analysis.bandwidth < candidates[best].analysis.bandwidth
                : candidates[i].analysis.profile < candidates[best].analysis.profile;
            if (better) best = i;
        }

        auto result = std::move(candidates[best].reorder);
        result.method = "auto(" + result.method + ")";
        return result;
    }

    // Quick heuristic: pick ordering based on matrix structure
    static Result<Reordering<T>> quick(const UnifiedSparseMatrix<T>& A) {
        if (A.rows() != A.cols())
            return Status::invalid_argument("Matrix must be square", "graph_reorder");

        i64 n = A.rows();
        f64 density = A.density();

        if (n <= 100 || density > 0.1)
            return Reordering<T>::reverse_cuthill_mckee(A);
        if (n <= 5000)
            return Reordering<T>::sloan(A);
        return Reordering<T>::reverse_cuthill_mckee(A);
    }
};

} // namespace hola::algo