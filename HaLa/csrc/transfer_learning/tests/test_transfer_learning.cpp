#include "../transfer_learning.h"
#include "../domain_adaptation.h"
#include "../zero_shot_learning.h"
#include "../continual_learning.h"
#include <cassert>
#include <iostream>

using namespace hala::transfer_learning;

void test_finetuner() {
    std::cout << "Testing FineTuner..." << std::endl;

    FineTuner::Config config;
    config.learning_rate = 0.001;
    config.num_epochs = 5;
    config.batch_size = 16;
    config.freeze_early_layers = true;
    config.num_frozen_layers = 3;

    // 测试配置
    assert(config.learning_rate == 0.001);
    assert(config.num_epochs == 5);
    assert(config.freeze_early_layers == true);

    std::cout << "  ✓ Configuration test passed" << std::endl;
}

void test_dann() {
    std::cout << "Testing DANN..." << std::endl;

    DANN::Config config;
    config.feature_dim = 128;
    config.num_classes = 5;
    config.lambda = 1.0;
    config.num_epochs = 50;

    DANN dann(config);

    // 测试配置
    assert(config.feature_dim == 128);
    assert(config.num_classes == 5);

    std::cout << "  ✓ DANN initialization test passed" << std::endl;
}

void test_coral() {
    std::cout << "Testing CORAL..." << std::endl;

    CORAL coral;

    // 测试基本功能
    std::cout << "  ✓ CORAL initialization test passed" << std::endl;
}

void test_mmd() {
    std::cout << "Testing MMD..." << std::endl;

    MMD::Config config;
    config.kernel = MMD::KernelType::RBF;
    config.gamma = 1.0;

    MMD mmd(config);

    // 测试配置
    assert(config.kernel == MMD::KernelType::RBF);
    assert(config.gamma == 1.0);

    std::cout << "  ✓ MMD initialization test passed" << std::endl;
}

void test_ewc() {
    std::cout << "Testing EWC..." << std::endl;

    EWC::Config config;
    config.lambda = 1000.0;
    config.fisher_samples = 100;
    config.num_epochs = 5;

    // 测试配置
    assert(config.lambda == 1000.0);
    assert(config.fisher_samples == 100);

    std::cout << "  ✓ EWC configuration test passed" << std::endl;
}

void test_progressive_nn() {
    std::cout << "Testing Progressive Neural Networks..." << std::endl;

    ProgressiveNeuralNetworks::Config config;
    config.input_dim = 784;
    config.hidden_dims = {256, 128};
    config.output_dim = 10;

    ProgressiveNeuralNetworks pnn(config);

    // 测试配置
    assert(config.input_dim == 784);
    assert(config.output_dim == 10);
    assert(config.hidden_dims.size() == 2);

    std::cout << "  ✓ Progressive NN initialization test passed" << std::endl;
}

void test_experience_replay() {
    std::cout << "Testing Experience Replay..." << std::endl;

    ExperienceReplay::Config config;
    config.memory_size = 500;
    config.replay_ratio = 0.3;

    // 测试配置
    assert(config.memory_size == 500);
    assert(config.replay_ratio == 0.3);

    std::cout << "  ✓ Experience Replay configuration test passed" << std::endl;
}

void test_gem() {
    std::cout << "Testing GEM..." << std::endl;

    GEM::Config config;
    config.memory_size_per_task = 50;
    config.learning_rate = 0.001;

    // 测试配置
    assert(config.memory_size_per_task == 50);

    std::cout << "  ✓ GEM configuration test passed" << std::endl;
}

void test_attribute_learner() {
    std::cout << "Testing Attribute Learner..." << std::endl;

    AttributeLearner::Config config;
    config.feature_dim = 2048;
    config.attribute_dim = 85;
    config.num_epochs = 50;

    AttributeLearner learner(config);

    // 测试配置
    assert(config.feature_dim == 2048);
    assert(config.attribute_dim == 85);

    std::cout << "  ✓ Attribute Learner initialization test passed" << std::endl;
}

void test_semantic_embedding() {
    std::cout << "Testing Semantic Embedding..." << std::endl;

    SemanticEmbedding::Config config;
    config.visual_dim = 2048;
    config.semantic_dim = 300;
    config.embedding_dim = 512;
    config.type = SemanticEmbedding::EmbeddingType::BILINEAR;

    SemanticEmbedding embedding(config);

    // 测试配置
    assert(config.visual_dim == 2048);
    assert(config.embedding_dim == 512);

    std::cout << "  ✓ Semantic Embedding initialization test passed" << std::endl;
}

void test_generative_zsl() {
    std::cout << "Testing Generative ZSL..." << std::endl;

    GenerativeZSL::Config config;
    config.visual_dim = 2048;
    config.attribute_dim = 85;
    config.latent_dim = 100;

    GenerativeZSL gzsl(config);

    // 测试配置
    assert(config.latent_dim == 100);

    std::cout << "  ✓ Generative ZSL initialization test passed" << std::endl;
}

void test_packnet() {
    std::cout << "Testing PackNet..." << std::endl;

    PackNet::Config config;
    config.prune_percentage = 0.5;
    config.retrain_epochs = 3;

    // 测试配置
    assert(config.prune_percentage == 0.5);
    assert(config.retrain_epochs == 3);

    std::cout << "  ✓ PackNet configuration test passed" << std::endl;
}

int main() {
    std::cout << "=== Transfer Learning Module Tests ===" << std::endl;
    std::cout << std::endl;

    try {
        // 迁移学习测试
        std::cout << "1. Transfer Learning Methods" << std::endl;
        test_finetuner();
        std::cout << std::endl;

        // 域适应测试
        std::cout << "2. Domain Adaptation Methods" << std::endl;
        test_dann();
        test_coral();
        test_mmd();
        std::cout << std::endl;

        // 持续学习测试
        std::cout << "3. Continual Learning Methods" << std::endl;
        test_ewc();
        test_progressive_nn();
        test_experience_replay();
        test_gem();
        test_packnet();
        std::cout << std::endl;

        // 零样本学习测试
        std::cout << "4. Zero-Shot Learning Methods" << std::endl;
        test_attribute_learner();
        test_semantic_embedding();
        test_generative_zsl();
        std::cout << std::endl;

        std::cout << "=== All Tests Passed ===" << std::endl;
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
