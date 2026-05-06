#include "../continual_learning.h"
#include <iostream>
#include <vector>

using namespace hala::transfer_learning;

int main() {
    std::cout << "=== Continual Learning Examples ===" << std::endl;

    // EWC示例
    std::cout << "\n1. Elastic Weight Consolidation (EWC)" << std::endl;
    std::cout << "======================================" << std::endl;

    EWC::Config ewc_config;
    ewc_config.learning_rate = 0.001;
    ewc_config.lambda = 1000.0;
    ewc_config.num_epochs = 10;
    ewc_config.fisher_samples = 200;

    std::cout << "EWC Configuration:" << std::endl;
    std::cout << "  Lambda (regularization): " << ewc_config.lambda << std::endl;
    std::cout << "  Fisher samples: " << ewc_config.fisher_samples << std::endl;

    // 创建模型
    // auto model = create_model();
    // EWC ewc(model, ewc_config);

    // 学习多个任务
    std::cout << "\nLearning Task 1..." << std::endl;
    // ewc.learn_task(0, task1_data, task1_labels);

    std::cout << "Learning Task 2..." << std::endl;
    // ewc.learn_task(1, task2_data, task2_labels);

    std::cout << "Learning Task 3..." << std::endl;
    // ewc.learn_task(2, task3_data, task3_labels);

    // 评估所有任务
    std::cout << "\nEvaluating all tasks:" << std::endl;
    // for (int task = 0; task < 3; ++task) {
    //     double acc = ewc.evaluate(test_data[task], test_labels[task], task);
    //     std::cout << "  Task " << task << " accuracy: " << acc << std::endl;
    // }

    // Progressive Neural Networks示例
    std::cout << "\n2. Progressive Neural Networks" << std::endl;
    std::cout << "===============================" << std::endl;

    ProgressiveNeuralNetworks::Config pnn_config;
    pnn_config.input_dim = 784;
    pnn_config.hidden_dims = {256, 256};
    pnn_config.output_dim = 10;
    pnn_config.learning_rate = 0.001;

    std::cout << "PNN Configuration:" << std::endl;
    std::cout << "  Input dim: " << pnn_config.input_dim << std::endl;
    std::cout << "  Hidden dims: [";
    for (size_t i = 0; i < pnn_config.hidden_dims.size(); ++i) {
        std::cout << pnn_config.hidden_dims[i];
        if (i < pnn_config.hidden_dims.size() - 1) std::cout << ", ";
    }
    std::cout << "]" << std::endl;

    ProgressiveNeuralNetworks pnn(pnn_config);

    std::cout << "\nAdding columns for new tasks..." << std::endl;
    // pnn.learn_task(0, task1_data, task1_labels);
    // pnn.learn_task(1, task2_data, task2_labels);

    // Experience Replay示例
    std::cout << "\n3. Experience Replay" << std::endl;
    std::cout << "=====================" << std::endl;

    ExperienceReplay::Config replay_config;
    replay_config.memory_size = 1000;
    replay_config.replay_ratio = 0.5;
    replay_config.num_epochs = 10;

    std::cout << "Experience Replay Configuration:" << std::endl;
    std::cout << "  Memory size: " << replay_config.memory_size << std::endl;
    std::cout << "  Replay ratio: " << replay_config.replay_ratio << std::endl;

    // auto model2 = create_model();
    // ExperienceReplay replay(model2, replay_config);

    std::cout << "\nLearning with experience replay..." << std::endl;
    // replay.learn_task(0, task1_data, task1_labels);
    // replay.learn_task(1, task2_data, task2_labels);

    // GEM示例
    std::cout << "\n4. Gradient Episodic Memory (GEM)" << std::endl;
    std::cout << "===================================" << std::endl;

    GEM::Config gem_config;
    gem_config.memory_size_per_task = 100;
    gem_config.learning_rate = 0.001;

    std::cout << "GEM Configuration:" << std::endl;
    std::cout << "  Memory per task: " << gem_config.memory_size_per_task << std::endl;

    // auto model3 = create_model();
    // GEM gem(model3, gem_config);

    std::cout << "\nLearning with gradient constraints..." << std::endl;
    // gem.learn_task(0, task1_data, task1_labels);
    // gem.learn_task(1, task2_data, task2_labels);

    // PackNet示例
    std::cout << "\n5. PackNet" << std::endl;
    std::cout << "==========" << std::endl;

    PackNet::Config packnet_config;
    packnet_config.prune_percentage = 0.5;
    packnet_config.retrain_epochs = 5;

    std::cout << "PackNet Configuration:" << std::endl;
    std::cout << "  Prune percentage: " << packnet_config.prune_percentage << std::endl;
    std::cout << "  Retrain epochs: " << packnet_config.retrain_epochs << std::endl;

    // auto model4 = create_model();
    // PackNet packnet(model4, packnet_config);

    std::cout << "\nLearning with network pruning and packing..." << std::endl;
    // packnet.learn_task(0, task1_data, task1_labels);
    // packnet.learn_task(1, task2_data, task2_labels);

    std::cout << "\n=== Continual Learning Completed ===" << std::endl;

    return 0;
}
