#include "causal_graph.hpp"
#include <queue>
#include <stack>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace causal {

// DAG 实现
DAG::DAG(int num_nodes) : num_nodes_(num_nodes) {
    adj_list_.resize(num_nodes_);
    parents_.resize(num_nodes_);
    children_.resize(num_nodes_);

    for (int i = 0; i < num_nodes_; ++i) {
        node_names_.push_back("X" + std::to_string(i));
        name_to_id_["X" + std::to_string(i)] = i;
    }
}

DAG::DAG(const std::vector<std::string>& node_names)
    : num_nodes_(node_names.size()), node_names_(node_names) {
    adj_list_.resize(num_nodes_);
    parents_.resize(num_nodes_);
    children_.resize(num_nodes_);

    for (int i = 0; i < num_nodes_; ++i) {
        name_to_id_[node_names[i]] = i;
    }
}

void DAG::add_edge(int from, int to) {
    if (from < 0 || from >= num_nodes_ || to < 0 || to >= num_nodes_) {
        throw std::out_of_range("Node index out of range");
    }

    if (std::find(adj_list_[from].begin(), adj_list_[from].end(), to) != adj_list_[from].end()) {
        return;  // Edge already exists
    }

    adj_list_[from].push_back(to);
    parents_[to].push_back(from);
    children_[from].push_back(to);

    if (has_cycle()) {
        // Rollback
        adj_list_[from].pop_back();
        parents_[to].pop_back();
        children_[from].pop_back();
        throw std::runtime_error("Adding this edge would create a cycle");
    }
}

void DAG::add_edge(const std::string& from, const std::string& to) {
    int from_id = get_node_id(from);
    int to_id = get_node_id(to);
    add_edge(from_id, to_id);
}

void DAG::remove_edge(int from, int to) {
    auto it = std::find(adj_list_[from].begin(), adj_list_[from].end(), to);
    if (it != adj_list_[from].end()) {
        adj_list_[from].erase(it);
    }

    auto it2 = std::find(parents_[to].begin(), parents_[to].end(), from);
    if (it2 != parents_[to].end()) {
        parents_[to].erase(it2);
    }

    auto it3 = std::find(children_[from].begin(), children_[from].end(), to);
    if (it3 != children_[from].end()) {
        children_[from].erase(it3);
    }
}

bool DAG::has_edge(int from, int to) const {
    return std::find(adj_list_[from].begin(), adj_list_[from].end(), to) != adj_list_[from].end();
}

bool DAG::has_cycle_util(int v, std::vector<bool>& visited, std::vector<bool>& rec_stack) const {
    visited[v] = true;
    rec_stack[v] = true;

    for (int neighbor : adj_list_[v]) {
        if (!visited[neighbor]) {
            if (has_cycle_util(neighbor, visited, rec_stack)) {
                return true;
            }
        } else if (rec_stack[neighbor]) {
            return true;
        }
    }

    rec_stack[v] = false;
    return false;
}

bool DAG::is_acyclic() const {
    std::vector<bool> visited(num_nodes_, false);
    std::vector<bool> rec_stack(num_nodes_, false);

    for (int i = 0; i < num_nodes_; ++i) {
        if (!visited[i]) {
            if (has_cycle_util(i, visited, rec_stack)) {
                return false;
            }
        }
    }
    return true;
}

int DAG::num_edges() const {
    int count = 0;
    for (const auto& neighbors : adj_list_) {
        count += neighbors.size();
    }
    return count;
}

std::vector<int> DAG::get_parents(int node) const {
    if (node < 0 || node >= num_nodes_) {
        throw std::out_of_range("Node index out of range");
    }
    return parents_[node];
}

std::vector<int> DAG::get_children(int node) const {
    if (node < 0 || node >= num_nodes_) {
        throw std::out_of_range("Node index out of range");
    }
    return children_[node];
}

std::vector<int> DAG::get_ancestors(int node) const {
    std::vector<int> ancestors;
    std::vector<bool> visited(num_nodes_, false);
    std::queue<int> q;

    for (int parent : parents_[node]) {
        q.push(parent);
        visited[parent] = true;
    }

    while (!q.empty()) {
        int curr = q.front();
        q.pop();
        ancestors.push_back(curr);

        for (int parent : parents_[curr]) {
            if (!visited[parent]) {
                q.push(parent);
                visited[parent] = true;
            }
        }
    }

    return ancestors;
}

std::vector<int> DAG::get_descendants(int node) const {
    std::vector<int> descendants;
    std::vector<bool> visited(num_nodes_, false);
    std::queue<int> q;

    for (int child : children_[node]) {
        q.push(child);
        visited[child] = true;
    }

    while (!q.empty()) {
        int curr = q.front();
        q.pop();
        descendants.push_back(curr);

        for (int child : children_[curr]) {
            if (!visited[child]) {
                q.push(child);
                visited[child] = true;
            }
        }
    }

    return descendants;
}

std::vector<int> DAG::topological_sort() const {
    std::vector<int> in_degree(num_nodes_, 0);
    for (int i = 0; i < num_nodes_; ++i) {
        for (int neighbor : adj_list_[i]) {
            in_degree[neighbor]++;
        }
    }

    std::queue<int> q;
    for (int i = 0; i < num_nodes_; ++i) {
        if (in_degree[i] == 0) {
            q.push(i);
        }
    }

    std::vector<int> result;
    while (!q.empty()) {
        int node = q.front();
        q.pop();
        result.push_back(node);

        for (int neighbor : adj_list_[node]) {
            in_degree[neighbor]--;
            if (in_degree[neighbor] == 0) {
                q.push(neighbor);
            }
        }
    }

    if (result.size() != static_cast<size_t>(num_nodes_)) {
        throw std::runtime_error("Graph contains a cycle");
    }

    return result;
}

bool DAG::d_separated(const std::vector<int>& X,
                     const std::vector<int>& Y,
                     const std::vector<int>& Z) const {
    // Bayes-Ball算法实现d-分离
    std::unordered_set<int> z_set(Z.begin(), Z.end());
    std::unordered_set<int> visited_up;
    std::unordered_set<int> visited_down;

    struct State {
        int node;
        bool from_child;  // true if coming from child, false if from parent
    };

    std::queue<State> q;
    for (int x : X) {
        q.push({x, false});
        q.push({x, true});
    }

    while (!q.empty()) {
        State state = q.front();
        q.pop();

        int node = state.node;
        bool from_child = state.from_child;

        // Check if we reached Y
        if (std::find(Y.begin(), Y.end(), node) != Y.end()) {
            return false;  // Not d-separated
        }

        // Mark as visited
        if (from_child) {
            if (visited_up.count(node)) continue;
            visited_up.insert(node);
        } else {
            if (visited_down.count(node)) continue;
            visited_down.insert(node);
        }

        bool in_z = z_set.count(node) > 0;

        if (from_child) {
            // Coming from child
            if (!in_z) {
                // Pass through to parents
                for (int parent : parents_[node]) {
                    q.push({parent, false});
                }
            }
            if (in_z) {
                // Bounce to children
                for (int child : children_[node]) {
                    q.push({child, true});
                }
            }
        } else {
            // Coming from parent
            if (!in_z) {
                // Pass through to children
                for (int child : children_[node]) {
                    q.push({child, false});
                }
                // Pass through to parents
                for (int parent : parents_[node]) {
                    q.push({parent, false});
                }
            }
        }
    }

    return true;  // d-separated
}

std::vector<int> DAG::markov_blanket(int node) const {
    std::unordered_set<int> blanket;

    // Add parents
    for (int parent : parents_[node]) {
        blanket.insert(parent);
    }

    // Add children
    for (int child : children_[node]) {
        blanket.insert(child);

        // Add co-parents (other parents of children)
        for (int co_parent : parents_[child]) {
            if (co_parent != node) {
                blanket.insert(co_parent);
            }
        }
    }

    return std::vector<int>(blanket.begin(), blanket.end());
}

std::string DAG::get_node_name(int id) const {
    if (id < 0 || id >= num_nodes_) {
        throw std::out_of_range("Node index out of range");
    }
    return node_names_[id];
}

int DAG::get_node_id(const std::string& name) const {
    auto it = name_to_id_.find(name);
    if (it == name_to_id_.end()) {
        throw std::runtime_error("Node name not found: " + name);
    }
    return it->second;
}

std::vector<std::vector<int>> DAG::to_adjacency_matrix() const {
    std::vector<std::vector<int>> adj_mat(num_nodes_, std::vector<int>(num_nodes_, 0));
    for (int i = 0; i < num_nodes_; ++i) {
        for (int j : adj_list_[i]) {
            adj_mat[i][j] = 1;
        }
    }
    return adj_mat;
}

void DAG::from_adjacency_matrix(const std::vector<std::vector<int>>& adj_mat) {
    if (adj_mat.size() != static_cast<size_t>(num_nodes_) ||
        adj_mat[0].size() != static_cast<size_t>(num_nodes_)) {
        throw std::invalid_argument("Adjacency matrix size mismatch");
    }

    // Clear existing edges
    adj_list_.clear();
    parents_.clear();
    children_.clear();
    adj_list_.resize(num_nodes_);
    parents_.resize(num_nodes_);
    children_.resize(num_nodes_);

    // Add edges from matrix
    for (int i = 0; i < num_nodes_; ++i) {
        for (int j = 0; j < num_nodes_; ++j) {
            if (adj_mat[i][j] != 0) {
                add_edge(i, j);
            }
        }
    }
}

// PDAG 实现
PDAG::PDAG(int num_nodes) : num_nodes_(num_nodes) {
    directed_adj_.resize(num_nodes_);
    undirected_adj_.resize(num_nodes_);
}

void PDAG::add_directed_edge(int from, int to) {
    if (std::find(directed_adj_[from].begin(), directed_adj_[from].end(), to) == directed_adj_[from].end()) {
        directed_adj_[from].push_back(to);
        edges_.push_back(Edge(from, to, EdgeType::DIRECTED));
    }
}

void PDAG::add_undirected_edge(int u, int v) {
    if (std::find(undirected_adj_[u].begin(), undirected_adj_[u].end(), v) == undirected_adj_[u].end()) {
        undirected_adj_[u].push_back(v);
        undirected_adj_[v].push_back(u);
        edges_.push_back(Edge(u, v, EdgeType::UNDIRECTED));
    }
}

void PDAG::add_bidirected_edge(int u, int v) {
    edges_.push_back(Edge(u, v, EdgeType::BIDIRECTED));
}

bool PDAG::has_directed_edge(int from, int to) const {
    return std::find(directed_adj_[from].begin(), directed_adj_[from].end(), to) != directed_adj_[from].end();
}

bool PDAG::has_undirected_edge(int u, int v) const {
    return std::find(undirected_adj_[u].begin(), undirected_adj_[u].end(), v) != undirected_adj_[u].end();
}

DAG PDAG::to_dag() const {
    DAG dag(num_nodes_);

    // Add all directed edges
    for (int i = 0; i < num_nodes_; ++i) {
        for (int j : directed_adj_[i]) {
            dag.add_edge(i, j);
        }
    }

    // Orient undirected edges arbitrarily (following topological order)
    for (const auto& edge : edges_) {
        if (edge.type == EdgeType::UNDIRECTED) {
            try {
                dag.add_edge(edge.from, edge.to);
            } catch (...) {
                dag.add_edge(edge.to, edge.from);
            }
        }
    }

    return dag;
}

std::vector<DAG> PDAG::get_all_dags() const {
    // 枚举所有可能的DAG（指数级复杂度）
    std::vector<DAG> result;
    // 简化实现：只返回一个默认方向
    result.push_back(to_dag());
    return result;
}

// 图工具函数实现
namespace graph_utils {

bool satisfies_backdoor_criterion(const DAG& dag, int treatment, int outcome,
                                 const std::vector<int>& adjustment_set) {
    // 1. 调整集不包含treatment的后代
    auto descendants = dag.get_descendants(treatment);
    for (int node : adjustment_set) {
        if (std::find(descendants.begin(), descendants.end(), node) != descendants.end()) {
            return false;
        }
    }

    // 2. 调整集阻断所有后门路径
    return dag.d_separated({treatment}, {outcome}, adjustment_set);
}

std::vector<int> find_minimal_backdoor_set(const DAG& dag, int treatment, int outcome) {
    int n = dag.num_nodes();
    std::vector<int> candidates;

    // 收集候选节点（不是treatment的后代）
    auto descendants = dag.get_descendants(treatment);
    for (int i = 0; i < n; ++i) {
        if (i != treatment && i != outcome &&
            std::find(descendants.begin(), descendants.end(), i) == descendants.end()) {
            candidates.push_back(i);
        }
    }

    // 尝试找到最小集合
    for (size_t size = 0; size <= candidates.size(); ++size) {
        // 生成所有size大小的子集
        std::vector<bool> selector(candidates.size(), false);
        std::fill(selector.begin(), selector.begin() + size, true);

        do {
            std::vector<int> subset;
            for (size_t i = 0; i < candidates.size(); ++i) {
                if (selector[i]) {
                    subset.push_back(candidates[i]);
                }
            }

            if (satisfies_backdoor_criterion(dag, treatment, outcome, subset)) {
                return subset;
            }
        } while (std::prev_permutation(selector.begin(), selector.end()));
    }

    return {};  // No valid set found
}

bool is_valid_instrument(const DAG& dag, int instrument, int treatment, int outcome) {
    // 1. Instrument影响treatment
    auto descendants = dag.get_descendants(instrument);
    if (std::find(descendants.begin(), descendants.end(), treatment) == descendants.end()) {
        return false;
    }

    // 2. Instrument不直接影响outcome（除了通过treatment）
    if (dag.d_separated({instrument}, {outcome}, {treatment})) {
        return true;
    }

    return false;
}

} // namespace graph_utils

} // namespace causal
} // namespace hala
