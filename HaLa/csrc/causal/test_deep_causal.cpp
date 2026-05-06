#include "../deep_causal.hpp"
#include "../causal_graph.hpp"
#include <iostream>
#include <torch/torch.h>

using namespace hala::causal;

void test_causal_vae() {
    std::cout << "=== 测试 Causal VAE ===" << std::endl;

    // 创建因果结构
    DAG dag(4);
    dag.add_edge(0, 1);
    dag.add_edge(0, 2);
    dag.add_edge(1, 3);
    dag.add_edge(2, 3);

    // 创建模型
    int input_dim = 10;
    int hidden_dim = 64;
    int latent_dim = 4;
    CausalVAE vae(input_dim, hidden_dim, latent_dim, dag, 1.0);

    // 生成训练数据
    auto data = torch::randn({100, input_dim});

    std::cout << "训练 Causal VAE..." << std::endl;
    vae.train(data, 10, 0.001);

    // 学习表示
    auto representation = vae.learn_representation(data);
    std::cout << "表示维度: " << representation.sizes() << std::endl;

    // 解耦
    auto components = vae.disentangle(data);
    std::cout << "解耦成分数: " << components.size() << std::endl;

    // 干预
    std::unordered_map<int, double> interventions = {{0, 1.0}};
    auto counterfactual = vae.intervene(data.slice(0, 0, 1), interventions);
    std::cout << "反事实维度: " << counterfactual.sizes() << std::endl;

    std::cout << "Causal VAE 测试完成\n" << std::endl;
}

void test_causal_ica() {
    std::cout << "=== 测试 Causal ICA ===" << std::endl;

    // 创建模型
    int n_components = 3;
    CausalICA ica(n_components);

    // 生成混合数据
    auto sources = torch::randn({100, n_components});
    auto mixing_matrix = torch::randn({n_components, n_components});
    auto mixed_data = torch::mm(sources, mixing_matrix.t());

    std::cout << "拟合 ICA..." << std::endl;
    ica.fit(mixed_data, 100);

    // 分离源信号
    auto separated = ica.transform(mixed_data);
    std::cout << "分离信号维度: " << separated.sizes() << std::endl;

    // 获取因果顺序
    auto causal_order = ica.get_causal_order();
    std::cout << "因果顺序: ";
    for (int node : causal_order) {
        std::cout << node << " ";
    }
    std::cout << std::endl;

    std::cout << "Causal ICA 测试完成\n" << std::endl;
}

void test_causal_gan() {
    std::cout << "=== 测试 Causal GAN ===" << std::endl;

    // 创建因果结构
    DAG dag(3);
    dag.add_edge(0, 1);
    dag.add_edge(1, 2);

    // 创建模型
    int noise_dim = 10;
    int output_dim = 3;
    CausalGAN gan(noise_dim, output_dim, dag);

    // 生成真实数据
    auto real_data = torch::randn({100, output_dim});

    std::cout << "训练 Causal GAN..." << std::endl;
    gan.train(real_data, 5, 0.0002, 0.0002, 1.0);

    // 生成样本
    auto generated = gan.generate(10);
    std::cout << "生成样本维度: " << generated.sizes() << std::endl;

    // 条件生成
    auto conditions = torch::tensor({1.0, 0.5, -0.5});
    auto conditional = gan.conditional_generate(conditions, 10);
    std::cout << "条件生成维度: " << conditional.sizes() << std::endl;

    // 反事实生成
    std::unordered_map<int, double> interventions = {{0, 2.0}};
    auto counterfactual = gan.counterfactual_generate(real_data.slice(0, 0, 10), interventions);
    std::cout << "反事实生成维度: " << counterfactual.sizes() << std::endl;

    std::cout << "Causal GAN 测试完成\n" << std::endl;
}

void test_causal_q_learning() {
    std::cout << "=== 测试 Causal Q-Learning ===" << std::endl;

    // 创建因果MDP
    CausalRL::CausalMDP mdp;
    mdp.n_states = 4;
    mdp.n_actions = 2;

    DAG state_graph(4);
    state_graph.add_edge(0, 1);
    state_graph.add_edge(1, 2);
    state_graph.add_edge(2, 3);
    mdp.state_causal_graph = state_graph;

    // 创建Q-Learning模型
    CausalQLearning cql(4, 2, 0.99, 0.001);

    // 生成轨迹数据
    auto states = torch::randn({100, 4});
    auto actions = torch::randint(0, 2, {100}).to(torch::kLong);
    auto rewards = torch::randn({100});
    auto next_states = torch::randn({100, 4});

    std::cout << "训练 Causal Q-Learning..." << std::endl;
    cql.train(states, actions, rewards, next_states, mdp);

    // 学习策略
    auto trajectories = torch::randn({100, 4});
    auto policy = cql.learn_policy(mdp, trajectories);
    std::cout << "策略维度: " << policy.sizes() << std::endl;

    // 反事实策略评估
    double value = cql.counterfactual_policy_evaluation(policy, trajectories, mdp);
    std::cout << "策略价值: " << value << std::endl;

    std::cout << "Causal Q-Learning 测试完成\n" << std::endl;
}

void test_counterfactual_prediction() {
    std::cout << "=== 测试反事实预测 ===" << std::endl;

    // 创建因果图和生成模型
    DAG dag(3);
    dag.add_edge(0, 1);
    dag.add_edge(1, 2);

    auto gan = std::make_shared<CausalGAN>(10, 3, dag);

    // 创建反事实预测器
    CounterfactualPrediction predictor(gan, dag);

    // 观察数据
    auto observed = torch::randn({5, 3});

    // 干预
    std::unordered_map<int, double> interventions = {{0, 1.5}};

    std::cout << "预测反事实结果..." << std::endl;
    auto result = predictor.predict(observed, interventions);

    std::cout << "预测维度: " << result.predictions.sizes() << std::endl;
    std::cout << "置信度维度: " << result.confidence.sizes() << std::endl;
    std::cout << "下界维度: " << result.lower_bounds.sizes() << std::endl;
    std::cout << "上界维度: " << result.upper_bounds.sizes() << std::endl;

    std::cout << "反事实预测测试完成\n" << std::endl;
}

void test_causal_transfer_learning() {
    std::cout << "=== 测试因果迁移学习 ===" << std::endl;

    // 创建源领域
    std::vector<CausalTransferLearning::Domain> sources;

    for (int i = 0; i < 2; ++i) {
        CausalTransferLearning::Domain domain;
        domain.data = torch::randn({100, 10});
        domain.name = "Source_" + std::to_string(i);

        DAG dag(3);
        dag.add_edge(0, 1);
        dag.add_edge(1, 2);
        domain.causal_graph = dag;

        sources.push_back(domain);
    }

    // 创建目标领域
    CausalTransferLearning::Domain target;
    target.data = torch::randn({50, 10});
    target.name = "Target";
    DAG target_dag(3);
    target_dag.add_edge(0, 1);
    target_dag.add_edge(1, 2);
    target.causal_graph = target_dag;

    // 创建迁移学习模型
    CausalTransferLearning transfer(
        sources, target,
        CausalTransferLearning::Method::INVARIANT_PREDICTION
    );

    std::cout << "识别不变机制..." << std::endl;
    auto invariant_mechanisms = transfer.identify_invariant_mechanisms();
    std::cout << "不变机制数: " << invariant_mechanisms.size() << std::endl;

    // 学习不变特征
    std::vector<torch::Tensor> domain_data;
    for (const auto& domain : sources) {
        domain_data.push_back(domain.data);
    }
    domain_data.push_back(target.data);

    auto invariant_features = transfer.learn_invariant_features(domain_data);
    std::cout << "不变特征维度: " << invariant_features.sizes() << std::endl;

    std::cout << "因果迁移学习测试完成\n" << std::endl;
}

void test_causal_attention() {
    std::cout << "=== 测试因果注意力 ===" << std::endl;

    // 创建因果结构
    DAG dag(4);
    dag.add_edge(0, 1);
    dag.add_edge(1, 2);
    dag.add_edge(2, 3);

    // 创建因果注意力层
    deep_causal_utils::CausalAttention attention(64, dag);

    // 输入数据
    auto input = torch::randn({10, 4, 64});  // [batch, seq, dim]

    std::cout << "应用因果注意力..." << std::endl;
    auto output = attention.forward(input);
    std::cout << "输出维度: " << output.sizes() << std::endl;

    std::cout << "因果注意力测试完成\n" << std::endl;
}

void test_causal_transformer() {
    std::cout << "=== 测试因果Transformer ===" << std::endl;

    // 创建因果结构
    DAG dag(4);
    dag.add_edge(0, 1);
    dag.add_edge(1, 2);
    dag.add_edge(2, 3);

    // 创建因果Transformer
    deep_causal_utils::CausalTransformer transformer(64, 3, dag);

    // 输入数据
    auto input = torch::randn({10, 4, 64});

    std::cout << "应用因果Transformer..." << std::endl;
    auto output = transformer.forward(input);
    std::cout << "输出维度: " << output.sizes() << std::endl;

    std::cout << "因果Transformer测试完成\n" << std::endl;
}

int main() {
    std::cout << "HaLa 深度因果学习模块测试\n" << std::endl;

    try {
        test_causal_vae();
        test_causal_ica();
        test_causal_gan();
        test_causal_q_learning();
        test_counterfactual_prediction();
        test_causal_transfer_learning();
        test_causal_attention();
        test_causal_transformer();

        std::cout << "\n所有深度学习测试完成!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
