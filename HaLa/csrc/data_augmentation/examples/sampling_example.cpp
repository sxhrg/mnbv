#include "../data_augmentation.hpp"
#include <iostream>

using namespace hala::data_augmentation;

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Sampling Example ===" << std::endl;
    std::cout << std::endl;

    // Create sample dataset
    std::vector<float> data;
    std::vector<int> labels;

    for (int i = 0; i < 100; ++i) {
        data.push_back(static_cast<float>(i));
        labels.push_back(i % 3);  // 3 classes
    }

    std::cout << "Dataset size: " << data.size() << std::endl;
    std::cout << std::endl;

    // Example 1: Random sampling with replacement
    std::cout << "--- Example 1: Random Sampling with Replacement ---" << std::endl;

    RandomSampler<float> sampler(42);
    auto sampled = sampler.sample(data, 10, true);

    std::cout << "Sampled 10 items with replacement: ";
    for (float val : sampled) std::cout << val << " ";
    std::cout << std::endl << std::endl;

    // Example 2: Random sampling without replacement
    std::cout << "--- Example 2: Random Sampling without Replacement ---" << std::endl;

    auto sampled_no_replace = sampler.sample(data, 10, false);

    std::cout << "Sampled 10 items without replacement: ";
    for (float val : sampled_no_replace) std::cout << val << " ";
    std::cout << std::endl << std::endl;

    // Example 3: Stratified sampling
    std::cout << "--- Example 3: Stratified Sampling ---" << std::endl;

    // Count samples per class
    std::map<int, int> class_counts;
    for (int label : labels) {
        class_counts[label]++;
    }

    std::cout << "Original class distribution:" << std::endl;
    for (const auto& [label, count] : class_counts) {
        std::cout << "  Class " << label << ": " << count << " samples" << std::endl;
    }

    StratifiedSampler<float> strat_sampler(42);
    auto strat_sampled = strat_sampler.sample(data, labels, 30);

    std::cout << "Stratified sampled 30 items" << std::endl;
    std::cout << "Sample size: " << strat_sampled.size() << std::endl;
    std::cout << std::endl;

    // Example 4: Weighted sampling
    std::cout << "--- Example 4: Weighted Sampling ---" << std::endl;

    std::vector<float> small_data = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    std::vector<float> weights = {0.1f, 0.1f, 0.2f, 0.3f, 0.3f};  // Higher weight for larger values

    std::cout << "Data: ";
    for (float val : small_data) std::cout << val << " ";
    std::cout << std::endl;

    std::cout << "Weights: ";
    for (float w : weights) std::cout << w << " ";
    std::cout << std::endl;

    WeightedSampler<float> weighted_sampler(42);
    auto weighted_sampled = weighted_sampler.sample(small_data, weights, 10, true);

    std::cout << "Weighted sampled 10 items: ";
    for (float val : weighted_sampled) std::cout << val << " ";
    std::cout << std::endl << std::endl;

    // Example 5: Oversampling for imbalanced dataset
    std::cout << "--- Example 5: Oversampling (Imbalanced Dataset) ---" << std::endl;

    std::vector<float> imbalanced_data;
    std::vector<int> imbalanced_labels;

    // Class 0: 10 samples
    for (int i = 0; i < 10; ++i) {
        imbalanced_data.push_back(static_cast<float>(i));
        imbalanced_labels.push_back(0);
    }

    // Class 1: 50 samples
    for (int i = 0; i < 50; ++i) {
        imbalanced_data.push_back(static_cast<float>(i + 100));
        imbalanced_labels.push_back(1);
    }

    std::cout << "Original dataset:" << std::endl;
    std::cout << "  Class 0: 10 samples" << std::endl;
    std::cout << "  Class 1: 50 samples" << std::endl;
    std::cout << "  Total: " << imbalanced_data.size() << " samples" << std::endl;

    Oversampler<float> oversampler(42);
    auto [oversampled_data, oversampled_labels] = oversampler.oversample(
        imbalanced_data, imbalanced_labels);

    std::map<int, int> oversampled_counts;
    for (int label : oversampled_labels) {
        oversampled_counts[label]++;
    }

    std::cout << "After oversampling:" << std::endl;
    for (const auto& [label, count] : oversampled_counts) {
        std::cout << "  Class " << label << ": " << count << " samples" << std::endl;
    }
    std::cout << "  Total: " << oversampled_data.size() << " samples" << std::endl;
    std::cout << std::endl;

    // Example 6: Undersampling
    std::cout << "--- Example 6: Undersampling ---" << std::endl;

    Undersampler<float> undersampler(42);
    auto [undersampled_data, undersampled_labels] = undersampler.undersample(
        imbalanced_data, imbalanced_labels);

    std::map<int, int> undersampled_counts;
    for (int label : undersampled_labels) {
        undersampled_counts[label]++;
    }

    std::cout << "After undersampling:" << std::endl;
    for (const auto& [label, count] : undersampled_counts) {
        std::cout << "  Class " << label << ": " << count << " samples" << std::endl;
    }
    std::cout << "  Total: " << undersampled_data.size() << " samples" << std::endl;
    std::cout << std::endl;

    // Example 7: SMOTE
    std::cout << "--- Example 7: SMOTE (Synthetic Minority Over-sampling) ---" << std::endl;

    std::vector<std::vector<float>> feature_data;
    std::vector<int> smote_labels;

    // Class 0: 5 samples (minority)
    for (int i = 0; i < 5; ++i) {
        feature_data.push_back({static_cast<float>(i), static_cast<float>(i * 2)});
        smote_labels.push_back(0);
    }

    // Class 1: 20 samples (majority)
    for (int i = 0; i < 20; ++i) {
        feature_data.push_back({static_cast<float>(i + 10), static_cast<float>(i + 10)});
        smote_labels.push_back(1);
    }

    std::cout << "Original dataset:" << std::endl;
    std::cout << "  Class 0: 5 samples (minority)" << std::endl;
    std::cout << "  Class 1: 20 samples (majority)" << std::endl;
    std::cout << "  Total: " << feature_data.size() << " samples" << std::endl;

    SMOTE smote(3, 42);
    auto [smote_data, smote_labels_result] = smote.oversample(feature_data, smote_labels);

    std::map<int, int> smote_counts;
    for (int label : smote_labels_result) {
        smote_counts[label]++;
    }

    std::cout << "After SMOTE:" << std::endl;
    for (const auto& [label, count] : smote_counts) {
        std::cout << "  Class " << label << ": " << count << " samples" << std::endl;
    }
    std::cout << "  Total: " << smote_data.size() << " samples" << std::endl;
    std::cout << "  Synthetic samples generated: " << (smote_data.size() - feature_data.size()) << std::endl;

    std::cout << std::endl;
    std::cout << "=== Sampling Examples Complete ===" << std::endl;

    return 0;
}
