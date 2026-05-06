#include "../bayesian_network.hpp"
#include <iostream>
#include <random>

using namespace hala::bayesian;

int main() {
    std::cout << "=== Bayesian Network Example ===" << std::endl;

    // 创建一个简单的贝叶斯网络：Rain -> Sprinkler -> GrassWet
    BayesianNetwork bn;

    // 添加变量
    bn.addVariable("Rain", 2);        // 0: No, 1: Yes
    bn.addVariable("Sprinkler", 2);   // 0: Off, 1: On
    bn.addVariable("GrassWet", 2);    // 0: No, 1: Yes

    // 添加边
    bn.addEdge("Rain", "Sprinkler");
    bn.addEdge("Rain", "GrassWet");
    bn.addEdge("Sprinkler", "GrassWet");

    // 设置CPT
    // P(Rain)
    auto rain_cpt = std::make_shared<ConditionalProbabilityTable>(
        "Rain", std::vector<std::string>{}, std::vector<int>{});
    rain_cpt->setProbability({}, 0, 0.8);  // P(Rain=No) = 0.8
    rain_cpt->setProbability({}, 1, 0.2);  // P(Rain=Yes) = 0.2
    bn.setCPT("Rain", rain_cpt);

    // P(Sprinkler | Rain)
    auto sprinkler_cpt = std::make_shared<ConditionalProbabilityTable>(
        "Sprinkler", std::vector<std::string>{"Rain"}, std::vector<int>{2});
    sprinkler_cpt->setProbability({0}, 0, 0.4);  // P(Sprinkler=Off | Rain=No)
    sprinkler_cpt->setProbability({0}, 1, 0.6);  // P(Sprinkler=On | Rain=No)
    sprinkler_cpt->setProbability({1}, 0, 0.9);  // P(Sprinkler=Off | Rain=Yes)
    sprinkler_cpt->setProbability({1}, 1, 0.1);  // P(Sprinkler=On | Rain=Yes)
    bn.setCPT("Sprinkler", sprinkler_cpt);

    std::cout << "\nBayesian Network created successfully!" << std::endl;
    std::cout << "Variables: Rain, Sprinkler, GrassWet" << std::endl;

    // 拓扑排序
    auto topo_order = bn.topologicalSort();
    std::cout << "\nTopological order: ";
    for (const auto& var : topo_order) {
        std::cout << var << " ";
    }
    std::cout << std::endl;

    // 前向采样
    std::cout << "\n=== Forward Sampling ===" << std::endl;
    for (int i = 0; i < 5; ++i) {
        auto sample = bn.forwardSample();
        std::cout << "Sample " << i + 1 << ": ";
        for (const auto& [var, val] : sample) {
            std::cout << var << "=" << val << " ";
        }
        std::cout << std::endl;
    }

    // Gibbs采样
    std::cout << "\n=== Gibbs Sampling ===" << std::endl;
    std::unordered_map<std::string, int> evidence = {{"GrassWet", 1}};
    auto gibbs_samples = bn.gibbsSampling(evidence, 100, 50);

    // 统计结果
    int rain_count = 0;
    for (const auto& sample : gibbs_samples) {
        if (sample.at("Rain") == 1) {
            rain_count++;
        }
    }

    std::cout << "P(Rain=Yes | GrassWet=Yes) ≈ "
              << static_cast<double>(rain_count) / gibbs_samples.size()
              << std::endl;

    std::cout << "\n=== Example completed ===" << std::endl;

    return 0;
}
