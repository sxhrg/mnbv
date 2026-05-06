#pragma once

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>
#include <stdexcept>
#include <algorithm>

namespace hala {
namespace causal {

// 边类型
enum class EdgeType {
    DIRECTED,      // 有向边 X -> Y
    UNDIRECTED,    // 无向边 X - Y
    BIDIRECTED     // 双向边 X <-> Y
};

// 图的边
struct Edge {
    int from;
    int to;
    EdgeType type;
    double weight;

    Edge(int f, int t, EdgeType et = EdgeType::DIRECTED, double w = 1.0)
        : from(f), to(t), type(et), weight(w) {}
};

// DAG (有向无环图)
class DAG {
private:
    int num_nodes_;
    std::vector<std::string> node_names_;
    std::unordered_map<std::string, int> name_to_id_;
    std::vector<std::vector<int>> adj_list_;      // 邻接表
    std::vector<std::vector<int>> parents_;       // 父节点
    std::vector<std::vector<int>> children_;      // 子节点

    bool has_cycle_util(int v, std::vector<bool>& visited,
                       std::vector<bool>& rec_stack) const;

public:
    DAG(int num_nodes);
    DAG(const std::vector<std::string>& node_names);

    // 基本操作
    void add_edge(int from, int to);
    void add_edge(const std::string& from, const std::string& to);
    void remove_edge(int from, int to);
    bool has_edge(int from, int to) const;

    // 图属性
    bool is_acyclic() const;
    bool has_cycle() const { return !is_acyclic(); }
    int num_nodes() const { return num_nodes_; }
    int num_edges() const;

    // 节点关系
    std::vector<int> get_parents(int node) const;
    std::vector<int> get_children(int node) const;
    std::vector<int> get_ancestors(int node) const;
    std::vector<int> get_descendants(int node) const;

    // 拓扑排序
    std::vector<int> topological_sort() const;

    // d-分离
    bool d_separated(const std::vector<int>& X,
                     const std::vector<int>& Y,
                     const std::vector<int>& Z) const;

    // 马尔可夫毯
    std::vector<int> markov_blanket(int node) const;

    // 节点名称
    std::string get_node_name(int id) const;
    int get_node_id(const std::string& name) const;

    // 图转换
    std::vector<std::vector<int>> to_adjacency_matrix() const;
    void from_adjacency_matrix(const std::vector<std::vector<int>>& adj_mat);
};

// 部分有向无环图 (PDAG)
class PDAG {
private:
    int num_nodes_;
    std::vector<Edge> edges_;
    std::vector<std::vector<int>> directed_adj_;
    std::vector<std::vector<int>> undirected_adj_;

public:
    PDAG(int num_nodes);

    void add_directed_edge(int from, int to);
    void add_undirected_edge(int u, int v);
    void add_bidirected_edge(int u, int v);

    bool has_directed_edge(int from, int to) const;
    bool has_undirected_edge(int u, int v) const;

    // 转换为DAG
    std::vector<DAG> get_all_dags() const;
    DAG to_dag() const;  // 使用默认方向

    int num_nodes() const { return num_nodes_; }
    const std::vector<Edge>& get_edges() const { return edges_; }
};

// 马尔可夫等价类
class MarkovEquivalenceClass {
private:
    PDAG cpdag_;  // Completed PDAG
    std::vector<DAG> equivalent_dags_;

public:
    explicit MarkovEquivalenceClass(const DAG& dag);

    const PDAG& get_cpdag() const { return cpdag_; }
    const std::vector<DAG>& get_equivalent_dags() const { return equivalent_dags_; }

    bool are_equivalent(const DAG& dag1, const DAG& dag2) const;

private:
    PDAG construct_cpdag(const DAG& dag);
    void enumerate_equivalent_dags();
};

// 结构因果模型 (SCM)
class StructuralCausalModel {
public:
    struct StructuralEquation {
        int target;
        std::vector<int> parents;
        std::function<double(const std::vector<double>&, double)> func;  // f(parents, noise)
    };

private:
    DAG dag_;
    std::vector<StructuralEquation> equations_;
    std::unordered_map<int, std::function<double()>> noise_distributions_;

public:
    explicit StructuralCausalModel(const DAG& dag);

    void set_equation(int node,
                     const std::function<double(const std::vector<double>&, double)>& func);
    void set_noise_distribution(int node, const std::function<double()>& dist);

    // 观察数据生成
    std::vector<double> sample() const;
    std::vector<std::vector<double>> sample(int n_samples) const;

    // 干预 (do-operator)
    std::vector<double> do_intervention(const std::unordered_map<int, double>& interventions) const;
    std::vector<std::vector<double>> do_intervention(
        const std::unordered_map<int, double>& interventions, int n_samples) const;

    // 反事实
    std::vector<double> counterfactual(
        const std::vector<double>& observed,
        const std::unordered_map<int, double>& interventions) const;

    const DAG& get_dag() const { return dag_; }
};

// 因果图工具函数
namespace graph_utils {
    // 后门准则
    bool satisfies_backdoor_criterion(const DAG& dag, int treatment, int outcome,
                                     const std::vector<int>& adjustment_set);

    std::vector<std::vector<int>> find_backdoor_adjustment_sets(
        const DAG& dag, int treatment, int outcome);

    std::vector<int> find_minimal_backdoor_set(
        const DAG& dag, int treatment, int outcome);

    // 前门准则
    bool satisfies_frontdoor_criterion(const DAG& dag, int treatment, int outcome,
                                      const std::vector<int>& mediator_set);

    std::vector<std::vector<int>> find_frontdoor_adjustment_sets(
        const DAG& dag, int treatment, int outcome);

    // 工具变量
    bool is_valid_instrument(const DAG& dag, int instrument,
                            int treatment, int outcome);

    std::vector<int> find_instruments(const DAG& dag, int treatment, int outcome);

    // 图操作
    DAG moralize(const DAG& dag);
    std::vector<std::vector<int>> find_v_structures(const DAG& dag);
    bool is_collider(const DAG& dag, int node, int parent1, int parent2);
}

} // namespace causal
} // namespace hala
