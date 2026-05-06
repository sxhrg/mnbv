#include "../bayesian_network.hpp"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace hala::bayesian;

void testBayesianNetwork() {
    std::cout << "Testing Bayesian Network..." << std::endl;

    BayesianNetwork bn;

    // 添加变量
    bn.addVariable("A", 2);
    bn.addVariable("B", 2);
    bn.addVariable("C", 2);

    assert(bn.hasVariable("A"));
    assert(bn.hasVariable("B"));
    assert(bn.hasVariable("C"));

    // 添加边
    bn.addEdge("A", "B");
    bn.addEdge("B", "C");

    // 检查拓扑排序
    auto topo = bn.topologicalSort();
    assert(topo.size() == 3);

    // 检查是否无环
    assert(bn.isAcyclic());

    std::cout << "  ✓ Basic operations" << std::endl;

    // 测试前向采样
    auto sample = bn.forwardSample();
    assert(sample.size() == 3);
    assert(sample.count("A") > 0);
    assert(sample.count("B") > 0);
    assert(sample.count("C") > 0);

    std::cout << "  ✓ Forward sampling" << std::endl;

    std::cout << "Bayesian Network tests passed!" << std::endl;
}

void testFactor() {
    std::cout << "Testing Factor..." << std::endl;

    std::vector<std::string> vars = {"A", "B"};
    std::vector<int> cards = {2, 2};

    Factor f1(vars, cards);
    f1.setValue({0, 0}, 0.1);
    f1.setValue({0, 1}, 0.2);
    f1.setValue({1, 0}, 0.3);
    f1.setValue({1, 1}, 0.4);

    assert(std::abs(f1.getValue({0, 0}) - 0.1) < 1e-6);
    assert(std::abs(f1.getValue({1, 1}) - 0.4) < 1e-6);

    std::cout << "  ✓ Factor operations" << std::endl;

    // 测试归一化
    f1.normalize();
    double sum = f1.getValue({0, 0}) + f1.getValue({0, 1}) +
                 f1.getValue({1, 0}) + f1.getValue({1, 1});
    assert(std::abs(sum - 1.0) < 1e-6);

    std::cout << "  ✓ Factor normalization" << std::endl;

    std::cout << "Factor tests passed!" << std::endl;
}

void testConditionalProbabilityTable() {
    std::cout << "Testing Conditional Probability Table..." << std::endl;

    // 无父节点的CPT
    ConditionalProbabilityTable cpt1("A", {}, {});

    // 有父节点的CPT
    ConditionalProbabilityTable cpt2("B", {"A"}, {2});

    cpt2.setProbability({0}, 0, 0.7);
    cpt2.setProbability({0}, 1, 0.3);
    cpt2.setProbability({1}, 0, 0.4);
    cpt2.setProbability({1}, 1, 0.6);

    assert(std::abs(cpt2.getProbability({0}, 0) - 0.7) < 1e-6);
    assert(std::abs(cpt2.getProbability({1}, 1) - 0.6) < 1e-6);

    std::cout << "  ✓ CPT operations" << std::endl;

    std::cout << "CPT tests passed!" << std::endl;
}

int main() {
    std::cout << "=== Bayesian Network Tests ===" << std::endl;

    try {
        testConditionalProbabilityTable();
        testFactor();
        testBayesianNetwork();

        std::cout << "\n✓ All tests passed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n✗ Test failed: " << e.what() << std::endl;
        return 1;
    }
}
