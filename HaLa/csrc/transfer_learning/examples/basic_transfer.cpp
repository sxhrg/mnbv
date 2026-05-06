#include "../transfer_learning.h"
#include "../domain_adaptation.h"
#include <iostream>
#include <vector>

using namespace hala::transfer_learning;

int main() {
    std::cout << "=== Fine-tuning Example ===" << std::endl;

    // 配置Fine-tuning
    FineTuner::Config config;
    config.learning_rate = 0.001;
    config.num_epochs = 10;
    config.batch_size = 32;
    config.freeze_early_layers = true;
    config.num_frozen_layers = 5;

    // 创建预训练模型（这里需要实际的模型实现）
    // auto pretrained_model = load_pretrained_model("resnet50");

    // 创建Fine-tuner
    // FineTuner finetuner(pretrained_model, config);

    std::cout << "Fine-tuning configuration:" << std::endl;
    std::cout << "  Learning rate: " << config.learning_rate << std::endl;
    std::cout << "  Epochs: " << config.num_epochs << std::endl;
    std::cout << "  Batch size: " << config.batch_size << std::endl;
    std::cout << "  Frozen layers: " << config.num_frozen_layers << std::endl;

    // 准备数据
    // std::vector<Tensor> source_data = load_source_data();
    // std::vector<Tensor> target_data = load_target_data();

    // 执行Fine-tuning
    std::cout << "\nStarting fine-tuning..." << std::endl;
    // finetuner.adapt(source_data, target_data);

    // 评估
    std::cout << "Fine-tuning completed!" << std::endl;

    // 保存模型
    // finetuner.save("finetuned_model.bin");

    std::cout << "\n=== DANN Domain Adaptation Example ===" << std::endl;

    // 配置DANN
    DANN::Config dann_config;
    dann_config.feature_dim = 256;
    dann_config.num_classes = 10;
    dann_config.learning_rate = 0.001;
    dann_config.lambda = 1.0;
    dann_config.num_epochs = 100;

    std::cout << "DANN configuration:" << std::endl;
    std::cout << "  Feature dim: " << dann_config.feature_dim << std::endl;
    std::cout << "  Num classes: " << dann_config.num_classes << std::endl;
    std::cout << "  Lambda: " << dann_config.lambda << std::endl;

    // 创建DANN
    DANN dann(dann_config);

    // 训练
    std::cout << "\nTraining DANN..." << std::endl;
    // dann.fit(source_data, source_labels, target_data);

    std::cout << "DANN training completed!" << std::endl;

    // 预测
    // Tensor test_input;
    // Tensor prediction = dann.predict(test_input);

    std::cout << "\n=== Feature Extraction Example ===" << std::endl;

    // 使用预训练模型作为特征提取器
    int feature_layer_idx = -2;  // 倒数第二层
    // FeatureExtractor extractor(pretrained_model, feature_layer_idx);

    std::cout << "Feature extraction from layer: " << feature_layer_idx << std::endl;

    // 提取特征并训练新分类器
    // extractor.adapt(source_data, target_data);

    std::cout << "Feature extraction completed!" << std::endl;

    return 0;
}
