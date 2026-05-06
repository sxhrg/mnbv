#include "../data_augmentation.hpp"
#include <iostream>

using namespace hala::data_augmentation;

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Data Loader Example ===" << std::endl;
    std::cout << std::endl;

    // Create sample dataset
    std::vector<ImageData> images;
    std::vector<int> labels;

    for (int i = 0; i < 100; ++i) {
        ImageData img(32, 32, 3);
        // Fill with some pattern
        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                img.at(y, x, 0) = static_cast<float>(i) / 100.0f;
                img.at(y, x, 1) = static_cast<float>(x) / 32.0f;
                img.at(y, x, 2) = static_cast<float>(y) / 32.0f;
            }
        }
        images.push_back(img);
        labels.push_back(i % 10);  // 10 classes
    }

    std::cout << "Dataset size: " << images.size() << " images" << std::endl;
    std::cout << "Number of classes: 10" << std::endl;
    std::cout << std::endl;

    // Example 1: Basic batch generator
    std::cout << "--- Example 1: Basic Batch Generator ---" << std::endl;

    BatchGenerator<ImageData, int> generator(images, labels, 16, true, 42);
    std::cout << "Batch size: " << generator.batch_size() << std::endl;
    std::cout << "Number of batches: " << generator.num_batches() << std::endl;

    int batch_count = 0;
    while (generator.has_next()) {
        auto [batch_data, batch_labels] = generator.next_batch();
        batch_count++;
        std::cout << "  Batch " << batch_count << ": " << batch_data.size()
                  << " samples, first label: " << batch_labels[0] << std::endl;
    }

    std::cout << std::endl;

    // Example 2: Data loader with augmentation
    std::cout << "--- Example 2: Data Loader with Augmentation ---" << std::endl;

    auto aug_pipeline = create_basic_image_training_pipeline();
    DataLoader<ImageData, int> loader(images, labels, 16, true, aug_pipeline, 42);

    std::cout << "Number of batches: " << loader.num_batches() << std::endl;

    for (int i = 0; i < 3; ++i) {
        auto [batch_data, batch_labels] = loader.next_batch();
        std::cout << "  Batch " << (i + 1) << ": " << batch_data.size()
                  << " augmented samples" << std::endl;
    }

    std::cout << std::endl;

    // Example 3: Train-test split
    std::cout << "--- Example 3: Train-Test Split ---" << std::endl;

    auto [train_split, test_split] = DatasetSplitter<ImageData, int>::train_test_split(
        images, labels, 0.2f, true, 42);

    std::cout << "Train set: " << train_split.data.size() << " samples" << std::endl;
    std::cout << "Test set: " << test_split.data.size() << " samples" << std::endl;
    std::cout << std::endl;

    // Example 4: K-fold split
    std::cout << "--- Example 4: K-Fold Split ---" << std::endl;

    auto folds = DatasetSplitter<ImageData, int>::k_fold_split(images, labels, 5, true, 42);

    std::cout << "Number of folds: " << folds.size() << std::endl;
    for (size_t i = 0; i < folds.size(); ++i) {
        std::cout << "  Fold " << (i + 1) << ": " << folds[i].data.size() << " samples" << std::endl;
    }

    std::cout << std::endl;

    // Example 5: Train-validation-test split
    std::cout << "--- Example 5: Train-Validation-Test Split ---" << std::endl;

    auto [train, val, test] = DatasetSplitter<ImageData, int>::train_val_test_split(
        images, labels, 0.15f, 0.15f, true, 42);

    std::cout << "Train set: " << train.data.size() << " samples" << std::endl;
    std::cout << "Validation set: " << val.data.size() << " samples" << std::endl;
    std::cout << "Test set: " << test.data.size() << " samples" << std::endl;
    std::cout << std::endl;

    // Example 6: Multiple epochs
    std::cout << "--- Example 6: Multiple Epochs ---" << std::endl;

    DataLoader<ImageData, int> epoch_loader(train.data, train.labels, 16, true, aug_pipeline, 42);

    for (int epoch = 0; epoch < 3; ++epoch) {
        std::cout << "Epoch " << (epoch + 1) << ":" << std::endl;

        int batch_num = 0;
        while (epoch_loader.has_next()) {
            auto [batch_data, batch_labels] = epoch_loader.next_batch();
            batch_num++;
            if (batch_num <= 2) {  // Print first 2 batches
                std::cout << "  Batch " << batch_num << ": " << batch_data.size()
                          << " samples" << std::endl;
            }
        }

        std::cout << "  Total batches: " << batch_num << std::endl;
        epoch_loader.reset();  // Reset for next epoch
    }

    std::cout << std::endl;

    // Example 7: Parallel data loader
    std::cout << "--- Example 7: Parallel Data Loader ---" << std::endl;

    ParallelDataLoader<ImageData, int> parallel_loader(
        images, labels, 32, 4, true, aug_pipeline, 42);

    std::cout << "Number of batches: " << parallel_loader.num_batches() << std::endl;
    std::cout << "Number of workers: 4" << std::endl;

    for (int i = 0; i < 3; ++i) {
        auto [batch_data, batch_labels] = parallel_loader.next_batch();
        std::cout << "  Batch " << (i + 1) << ": " << batch_data.size() << " samples" << std::endl;
    }

    std::cout << std::endl;

    // Example 8: Custom augmentation pipeline
    std::cout << "--- Example 8: Custom Augmentation Pipeline ---" << std::endl;

    auto custom_pipeline = create_image_pipeline();
    custom_pipeline->add(std::make_shared<RandomHorizontalFlip>(), 0.5f);
    custom_pipeline->add(std::make_shared<RandomVerticalFlip>(), 0.3f);
    custom_pipeline->add(std::make_shared<RandomRotation>(-45.0f, 45.0f), 0.4f);
    custom_pipeline->add(std::make_shared<ColorJitter>(0.3f, 0.3f, 0.3f, 0.2f), 0.6f);
    custom_pipeline->add(std::make_shared<GaussianNoise>(0.0f, 0.05f), 0.3f);
    custom_pipeline->add(std::make_shared<Cutout>(2, 8), 0.4f);

    DataLoader<ImageData, int> custom_loader(images, labels, 16, true, custom_pipeline, 42);

    std::cout << "Custom pipeline size: " << custom_pipeline->size() << " augmentations" << std::endl;

    for (int i = 0; i < 2; ++i) {
        auto [batch_data, batch_labels] = custom_loader.next_batch();
        std::cout << "  Batch " << (i + 1) << ": " << batch_data.size()
                  << " heavily augmented samples" << std::endl;
    }

    std::cout << std::endl;
    std::cout << "=== Data Loader Examples Complete ===" << std::endl;

    return 0;
}
