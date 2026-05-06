#include "bayesian_network.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <queue>

namespace hala {
namespace bayesian {

// ConditionalProbabilityTable 实现
ConditionalProbabilityTable::ConditionalProbabilityTable(
    const std::string& variable,
    const std::vector<std::string>& parents,
    const std::vector<int>& cardinalities)
    : variable_(variable), parents_(parents), parent_cardinalities_(cardinalities) {

    if (!parents.empty() && parents.size() != cardinalities.size()) {
        throw std::invalid_argument("Parents and cardinalities size mismatch");
    }

    cardinality_ = 0;
    int total_size = cardinality_;
    for (int card : cardinalities) {
        total_size *= card;
    }

    probabilities_ = Eigen::VectorXd::Zero(total_size);
}

int ConditionalProbabilityTable::getIndex(const std::vector<int>& parent_values, int value) const {
    if (parent_values.size() != parents_.size()) {
        throw std::invalid_argument("Parent values size mismatch");
    }

    int index = value;
    int multiplier = cardinality_;

    for (size_t i = 0; i < parent_values.size(); ++i) {
        index += parent_values[i] * multiplier;
        multiplier *= parent_cardinalities_[i];
    }

    return index;
}

void ConditionalProbabilityTable::setProbability(
    const std::vector<int>& parent_values, int value, double prob) {
    int index = getIndex(parent_values, value);
    probabilities_(index) = prob;
}

double ConditionalProbabilityTable::getProbability(
    const std::vector<int>& parent_values, int value) const {
    int index = getIndex(parent_values, value);
    return probabilities_(index);
}

void ConditionalProbabilityTable::normalize() {
    if (parents_.empty()) {
        double sum = probabilities_.sum();
        if (sum > 0) {
            probabilities_ /= sum;
        }
    } else {
        // 对每个父节点配置归一化
        int parent_configs = 1;
        for (int card : parent_cardinalities_) {
            parent_configs *= card;
        }

        for (int config = 0; config < parent_configs; ++config) {
            double sum = 0.0;
            for (int val = 0; val < cardinality_; ++val) {
                sum += probabilities_(config * cardinality_ + val);
            }

            if (sum > 0) {
                for (int val = 0; val < cardinality_; ++val) {
                    probabilities_(config * cardinality_ + val) /= sum;
                }
            }
        }
    }
}

// BayesianNetwork 实现
void BayesianNetwork::addVariable(const std::string& name, int cardinality) {
    if (nodes_.find(name) != nodes_.end()) {
        throw std::invalid_argument("Variable already exists: " + name);
    }

    BayesianNode node;
    node.name = name;
    node.cardinality = cardinality;
    nodes_[name] = node;
}

void BayesianNetwork::addEdge(const std::string& parent, const std::string& child) {
    if (nodes_.find(parent) == nodes_.end() || nodes_.find(child) == nodes_.end()) {
        throw std::invalid_argument("Parent or child variable not found");
    }

    nodes_[parent].children.push_back(child);
    nodes_[child].parents.push_back(parent);

    if (!isAcyclic()) {
        // 回滚
        nodes_[parent].children.pop_back();
        nodes_[child].parents.pop_back();
        throw std::invalid_argument("Adding edge would create a cycle");
    }
}

void BayesianNetwork::setCPT(const std::string& variable,
                            std::shared_ptr<ConditionalProbabilityTable> cpt) {
    if (nodes_.find(variable) == nodes_.end()) {
        throw std::invalid_argument("Variable not found: " + variable);
    }

    nodes_[variable].cpt = cpt;
}

bool BayesianNetwork::hasVariable(const std::string& name) const {
    return nodes_.find(name) != nodes_.end();
}

const BayesianNode& BayesianNetwork::getNode(const std::string& name) const {
    auto it = nodes_.find(name);
    if (it == nodes_.end()) {
        throw std::invalid_argument("Variable not found: " + name);
    }
    return it->second;
}

std::vector<std::string> BayesianNetwork::getVariables() const {
    std::vector<std::string> vars;
    for (const auto& pair : nodes_) {
        vars.push_back(pair.first);
    }
    return vars;
}

std::vector<std::string> BayesianNetwork::getParents(const std::string& variable) const {
    return getNode(variable).parents;
}

std::vector<std::string> BayesianNetwork::getChildren(const std::string& variable) const {
    return getNode(variable).children;
}

bool BayesianNetwork::hasCycleDFS(const std::string& node,
                                 std::unordered_set<std::string>& visited,
                                 std::unordered_set<std::string>& rec_stack) const {
    visited.insert(node);
    rec_stack.insert(node);

    const auto& children = nodes_.at(node).children;
    for (const auto& child : children) {
        if (visited.find(child) == visited.end()) {
            if (hasCycleDFS(child, visited, rec_stack)) {
                return true;
            }
        } else if (rec_stack.find(child) != rec_stack.end()) {
            return true;
        }
    }

    rec_stack.erase(node);
    return false;
}

bool BayesianNetwork::isAcyclic() const {
    std::unordered_set<std::string> visited;
    std::unordered_set<std::string> rec_stack;

    for (const auto& pair : nodes_) {
        if (visited.find(pair.first) == visited.end()) {
            if (hasCycleDFS(pair.first, visited, rec_stack)) {
                return false;
            }
        }
    }

    return true;
}

void BayesianNetwork::topologicalSortUtil(const std::string& node,
                                         std::unordered_set<std::string>& visited,
                                         std::vector<std::string>& stack) const {
    visited.insert(node);

    const auto& children = nodes_.at(node).children;
    for (const auto& child : children) {
        if (visited.find(child) == visited.end()) {
            topologicalSortUtil(child, visited, stack);
        }
    }

    stack.push_back(node);
}

std::vector<std::string> BayesianNetwork::topologicalSort() const {
    std::unordered_set<std::string> visited;
    std::vector<std::string> stack;

    for (const auto& pair : nodes_) {
        if (visited.find(pair.first) == visited.end()) {
            topologicalSortUtil(pair.first, visited, stack);
        }
    }

    std::reverse(stack.begin(), stack.end());
    return stack;
}

std::vector<std::string> BayesianNetwork::getMarkovBlanket(const std::string& variable) const {
    const auto& node = getNode(variable);
    std::unordered_set<std::string> blanket_set;

    // 添加父节点
    for (const auto& parent : node.parents) {
        blanket_set.insert(parent);
    }

    // 添加子节点
    for (const auto& child : node.children) {
        blanket_set.insert(child);

        // 添加子节点的其他父节点
        const auto& child_node = getNode(child);
        for (const auto& co_parent : child_node.parents) {
            if (co_parent != variable) {
                blanket_set.insert(co_parent);
            }
        }
    }

    return std::vector<std::string>(blanket_set.begin(), blanket_set.end());
}

void BayesianNetwork::learnParametersML(
    const std::vector<std::unordered_map<std::string, int>>& data) {

    for (auto& pair : nodes_) {
        const std::string& var = pair.first;
        BayesianNode& node = pair.second;

        std::vector<int> parent_cards;
        for (const auto& parent : node.parents) {
            parent_cards.push_back(nodes_[parent].cardinality);
        }

        auto cpt = std::make_shared<ConditionalProbabilityTable>(
            var, node.parents, parent_cards);

        // 计数
        std::unordered_map<std::vector<int>, std::unordered_map<int, int>,
                          std::hash<std::vector<int>>> counts;

        for (const auto& sample : data) {
            std::vector<int> parent_values;
            for (const auto& parent : node.parents) {
                parent_values.push_back(sample.at(parent));
            }

            int value = sample.at(var);
            counts[parent_values][value]++;
        }

        // 计算概率
        for (const auto& config : counts) {
            int total = 0;
            for (const auto& val_count : config.second) {
                total += val_count.second;
            }

            for (const auto& val_count : config.second) {
                double prob = static_cast<double>(val_count.second) / total;
                cpt->setProbability(config.first, val_count.first, prob);
            }
        }

        node.cpt = cpt;
    }
}

void BayesianNetwork::learnParametersMAP(
    const std::vector<std::unordered_map<std::string, int>>& data,
    double alpha) {

    for (auto& pair : nodes_) {
        const std::string& var = pair.first;
        BayesianNode& node = pair.second;

        std::vector<int> parent_cards;
        for (const auto& parent : node.parents) {
            parent_cards.push_back(nodes_[parent].cardinality);
        }

        auto cpt = std::make_shared<ConditionalProbabilityTable>(
            var, node.parents, parent_cards);

        // 使用Dirichlet先验计数
        std::unordered_map<std::vector<int>, std::unordered_map<int, double>,
                          std::hash<std::vector<int>>> counts;

        for (const auto& sample : data) {
            std::vector<int> parent_values;
            for (const auto& parent : node.parents) {
                parent_values.push_back(sample.at(parent));
            }

            int value = sample.at(var);
            counts[parent_values][value] += 1.0;
        }

        // 添加伪计数并计算概率
        for (auto& config : counts) {
            double total = alpha * node.cardinality;
            for (auto& val_count : config.second) {
                val_count.second += alpha;
                total += val_count.second;
            }

            for (const auto& val_count : config.second) {
                double prob = val_count.second / total;
                cpt->setProbability(config.first, val_count.first, prob);
            }
        }

        node.cpt = cpt;
    }
}

std::unordered_map<std::string, int> BayesianNetwork::forwardSample() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());

    std::unordered_map<std::string, int> sample;
    auto order = topologicalSort();

    for (const auto& var : order) {
        const auto& node = nodes_.at(var);

        std::vector<int> parent_values;
        for (const auto& parent : node.parents) {
            parent_values.push_back(sample[parent]);
        }

        std::vector<double> probs(node.cardinality);
        for (int val = 0; val < node.cardinality; ++val) {
            probs[val] = node.cpt->getProbability(parent_values, val);
        }

        std::discrete_distribution<> dist(probs.begin(), probs.end());
        sample[var] = dist(gen);
    }

    return sample;
}

std::unordered_map<std::string, int> BayesianNetwork::rejectionSample(
    const std::unordered_map<std::string, int>& evidence) const {

    while (true) {
        auto sample = forwardSample();

        bool consistent = true;
        for (const auto& ev : evidence) {
            if (sample[ev.first] != ev.second) {
                consistent = false;
                break;
            }
        }

        if (consistent) {
            return sample;
        }
    }
}

std::vector<std::unordered_map<std::string, int>> BayesianNetwork::gibbsSampling(
    const std::unordered_map<std::string, int>& evidence,
    int num_samples,
    int burn_in) const {

    static std::random_device rd;
    static std::mt19937 gen(rd());

    // 初始化样本
    auto current = forwardSample();
    for (const auto& ev : evidence) {
        current[ev.first] = ev.second;
    }

    std::vector<std::unordered_map<std::string, int>> samples;
    auto vars = getVariables();

    for (int iter = 0; iter < burn_in + num_samples; ++iter) {
        for (const auto& var : vars) {
            if (evidence.find(var) != evidence.end()) {
                continue;
            }

            const auto& node = nodes_.at(var);
            auto blanket = getMarkovBlanket(var);

            std::vector<double> probs(node.cardinality, 0.0);

            for (int val = 0; val < node.cardinality; ++val) {
                current[var] = val;

                std::vector<int> parent_values;
                for (const auto& parent : node.parents) {
                    parent_values.push_back(current[parent]);
                }

                double prob = node.cpt->getProbability(parent_values, val);

                for (const auto& child : node.children) {
                    const auto& child_node = nodes_.at(child);
                    std::vector<int> child_parent_values;
                    for (const auto& parent : child_node.parents) {
                        child_parent_values.push_back(current[parent]);
                    }
                    prob *= child_node.cpt->getProbability(child_parent_values, current[child]);
                }

                probs[val] = prob;
            }

            double sum = 0.0;
            for (double p : probs) sum += p;
            for (double& p : probs) p /= sum;

            std::discrete_distribution<> dist(probs.begin(), probs.end());
            current[var] = dist(gen);
        }

        if (iter >= burn_in) {
            samples.push_back(current);
        }
    }

    return samples;
}

// Factor 实现
Factor::Factor(const std::vector<std::string>& variables,
               const std::vector<int>& cardinalities)
    : variables_(variables), cardinalities_(cardinalities) {

    if (variables.size() != cardinalities.size()) {
        throw std::invalid_argument("Variables and cardinalities size mismatch");
    }

    int size = 1;
    for (int card : cardinalities) {
        size *= card;
    }

    values_ = Eigen::VectorXd::Ones(size);
}

int Factor::getIndex(const std::vector<int>& assignment) const {
    int index = 0;
    int multiplier = 1;

    for (size_t i = 0; i < assignment.size(); ++i) {
        index += assignment[i] * multiplier;
        multiplier *= cardinalities_[i];
    }

    return index;
}

std::vector<int> Factor::indexToAssignment(int index) const {
    std::vector<int> assignment(variables_.size());

    for (size_t i = 0; i < variables_.size(); ++i) {
        assignment[i] = index % cardinalities_[i];
        index /= cardinalities_[i];
    }

    return assignment;
}

void Factor::setValue(const std::vector<int>& assignment, double value) {
    int index = getIndex(assignment);
    values_(index) = value;
}

double Factor::getValue(const std::vector<int>& assignment) const {
    int index = getIndex(assignment);
    return values_(index);
}

Factor Factor::multiply(const Factor& other) const {
    std::vector<std::string> new_vars;
    std::vector<int> new_cards;
    std::unordered_map<std::string, int> var_to_idx;

    for (size_t i = 0; i < variables_.size(); ++i) {
        new_vars.push_back(variables_[i]);
        new_cards.push_back(cardinalities_[i]);
        var_to_idx[variables_[i]] = i;
    }

    for (size_t i = 0; i < other.variables_.size(); ++i) {
        if (var_to_idx.find(other.variables_[i]) == var_to_idx.end()) {
            new_vars.push_back(other.variables_[i]);
            new_cards.push_back(other.cardinalities_[i]);
            var_to_idx[other.variables_[i]] = new_vars.size() - 1;
        }
    }

    Factor result(new_vars, new_cards);

    int total_size = 1;
    for (int card : new_cards) {
        total_size *= card;
    }

    for (int i = 0; i < total_size; ++i) {
        auto assignment = result.indexToAssignment(i);

        std::vector<int> assign1, assign2;
        for (const auto& var : variables_) {
            assign1.push_back(assignment[var_to_idx[var]]);
        }
        for (const auto& var : other.variables_) {
            assign2.push_back(assignment[var_to_idx[var]]);
        }

        double val = getValue(assign1) * other.getValue(assign2);
        result.setValue(assignment, val);
    }

    return result;
}

void Factor::normalize() {
    double sum = values_.sum();
    if (sum > 0) {
        values_ /= sum;
    }
}

} // namespace bayesian
} // namespace hala