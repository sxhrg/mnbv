#include <iostream>
#include <vector>
#include <iomanip>
#include "../contrastive.hpp"

using namespace hala::contrastive;

// Helper function to print vector
void print_vector(const std::vector<double>& vec, const std::string& name) {
    std::cout << name << ": [";
    for (size_t i = 0; i < std::min(vec.size(), size_t(5)); ++i) {
        std::cout << std::fixed << std::setprecision(4) << vec[i];
        if (i < std::min(vec.size(), size_t(5)) - 1) std::cout << ", ";
    }
    if (vec.size() > 5) std::cout << ", ...";
    std::cout << "]" << std::endl;
}

// Test SimCLR
void test_simclr() {
    std::cout << "\n=== Testing SimCLR ===" << std::endl;

    SimCLR simclr(128, 0.5);

    // Create dummy embeddings
    std::vector<std::vector<double>> view1(4, std::vector<double>(256));
    std::vector<std::vector<double>> view2(4, std::vector<double>(256));

    // Initialize with random values
    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = 0; j < 256; ++j) {
            view1[i][j] = (double)rand() / RAND_MAX;
            view2[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Initialize projection matrix
    auto proj_matrix = simclr.initialize_projection(256, 128);

    // Train step
    auto result = simclr.train_step(view1, view2, proj_matrix);

    std::cout << "Loss: " << result.loss << std::endl;
    std::cout << "Embeddings shape: " << result.embeddings_i.size() << " x "
              << result.embeddings_i[0].size() << std::endl;
}

// Test MoCo
void test_moco() {
    std::cout << "\n=== Testing MoCo ===" << std::endl;

    MoCo moco(100, 0.999, 0.07);

    // Create dummy queries and keys
    std::vector<std::vector<double>> queries(4, std::vector<double>(128));
    std::vector<std::vector<double>> keys(4, std::vector<double>(128));

    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = 0; j < 128; ++j) {
            queries[i][j] = (double)rand() / RAND_MAX;
            keys[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Enqueue keys
    moco.enqueue(keys);
    std::cout << "Queue size: " << moco.get_queue_size() << std::endl;

    // Compute loss
    double loss = moco.compute_loss(queries, keys);
    std::cout << "Loss: " << loss << std::endl;
}

// Test BYOL
void test_byol() {
    std::cout << "\n=== Testing BYOL ===" << std::endl;

    BYOL byol(0.996, 256, 4096);

    // Create dummy predictions and targets
    std::vector<std::vector<double>> pred1(4, std::vector<double>(256));
    std::vector<std::vector<double>> target2(4, std::vector<double>(256));
    std::vector<std::vector<double>> pred2(4, std::vector<double>(256));
    std::vector<std::vector<double>> target1(4, std::vector<double>(256));

    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = 0; j < 256; ++j) {
            pred1[i][j] = (double)rand() / RAND_MAX;
            target2[i][j] = (double)rand() / RAND_MAX;
            pred2[i][j] = (double)rand() / RAND_MAX;
            target1[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Compute loss
    double loss = byol.compute_symmetric_loss(pred1, target2, pred2, target1);
    std::cout << "Loss: " << loss << std::endl;

    // Update momentum
    byol.update_momentum(100, 1000);
    std::cout << "Updated momentum: " << byol.get_momentum() << std::endl;
}

// Test SimSiam
void test_simsiam() {
    std::cout << "\n=== Testing SimSiam ===" << std::endl;

    SimSiam simsiam(2048, 512);

    // Create dummy predictions and projections
    std::vector<std::vector<double>> p1(4, std::vector<double>(2048));
    std::vector<std::vector<double>> z2(4, std::vector<double>(2048));
    std::vector<std::vector<double>> p2(4, std::vector<double>(2048));
    std::vector<std::vector<double>> z1(4, std::vector<double>(2048));

    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = 0; j < 2048; ++j) {
            p1[i][j] = (double)rand() / RAND_MAX;
            z2[i][j] = (double)rand() / RAND_MAX;
            p2[i][j] = (double)rand() / RAND_MAX;
            z1[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Compute loss
    double loss = simsiam.compute_loss(p1, z2, p2, z1);
    std::cout << "Loss: " << loss << std::endl;
}

// Test Barlow Twins
void test_barlow_twins() {
    std::cout << "\n=== Testing Barlow Twins ===" << std::endl;

    BarlowTwins barlow(0.005, 128);

    // Create dummy embeddings
    std::vector<std::vector<double>> z1(8, std::vector<double>(128));
    std::vector<std::vector<double>> z2(8, std::vector<double>(128));

    for (size_t i = 0; i < 8; ++i) {
        for (size_t j = 0; j < 128; ++j) {
            z1[i][j] = (double)rand() / RAND_MAX;
            z2[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Compute loss
    double loss = barlow.compute_loss(z1, z2);
    std::cout << "Loss: " << loss << std::endl;
    std::cout << "Lambda: " << barlow.get_lambda() << std::endl;
}

// Test Loss Functions
void test_loss_functions() {
    std::cout << "\n=== Testing Loss Functions ===" << std::endl;

    // NT-Xent Loss
    NTXentLoss ntxent(0.5, true);
    std::vector<std::vector<double>> emb_i(4, std::vector<double>(128, 0.5));
    std::vector<std::vector<double>> emb_j(4, std::vector<double>(128, 0.6));
    double ntxent_loss = ntxent.compute(emb_i, emb_j);
    std::cout << "NT-Xent Loss: " << ntxent_loss << std::endl;

    // Triplet Loss
    TripletLoss triplet(1.0, "euclidean");
    std::vector<std::vector<double>> anchor(4, std::vector<double>(128, 0.5));
    std::vector<std::vector<double>> positive(4, std::vector<double>(128, 0.6));
    std::vector<std::vector<double>> negative(4, std::vector<double>(128, 0.1));
    double triplet_loss = triplet.compute(anchor, positive, negative);
    std::cout << "Triplet Loss: " << triplet_loss << std::endl;

    // Supervised Contrastive Loss
    SupervisedContrastiveLoss sup_con(0.07);
    std::vector<std::vector<double>> embeddings(8, std::vector<double>(128));
    std::vector<int> labels = {0, 0, 1, 1, 2, 2, 0, 1};
    for (size_t i = 0; i < 8; ++i) {
        for (size_t j = 0; j < 128; ++j) {
            embeddings[i][j] = (double)rand() / RAND_MAX;
        }
    }
    double sup_loss = sup_con.compute(embeddings, labels);
    std::cout << "Supervised Contrastive Loss: " << sup_loss << std::endl;
}

// Test Data Augmentation
void test_augmentation() {
    std::cout << "\n=== Testing Data Augmentation ===" << std::endl;

    DataAugmentation aug(42);

    // Create dummy image
    std::vector<std::vector<double>> image(64, std::vector<double>(64, 0.5));

    // Random crop
    auto cropped = aug.random_crop(image, 32, 32);
    std::cout << "Cropped image shape: " << cropped.size() << " x " << cropped[0].size() << std::endl;

    // Gaussian blur
    auto blurred = aug.gaussian_blur(image, 5, 1.0);
    std::cout << "Blurred image shape: " << blurred.size() << " x " << blurred[0].size() << std::endl;

    // Mixup
    std::vector<double> data1(100, 0.5);
    std::vector<double> data2(100, 0.8);
    auto mixup_result = aug.mixup(data1, data2, 1.0);
    std::cout << "Mixup lambda: " << mixup_result.lambda << std::endl;
    print_vector(mixup_result.mixed_data, "Mixed data");
}

// Test Negative Sampling
void test_negative_sampling() {
    std::cout << "\n=== Testing Negative Sampling ===" << std::endl;

    NegativeSampler sampler(42);

    // Create dummy batch
    std::vector<std::vector<double>> batch(8, std::vector<double>(128));
    for (size_t i = 0; i < 8; ++i) {
        for (size_t j = 0; j < 128; ++j) {
            batch[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // In-batch negatives
    auto negatives = sampler.in_batch_negatives(batch, 0);
    std::cout << "In-batch negatives: " << negatives.size() << std::endl;

    // Memory bank
    MemoryBank memory(100);
    memory.add(batch);
    std::cout << "Memory bank size: " << memory.size() << " / " << memory.capacity() << std::endl;

    auto random_negs = memory.get_random(5);
    std::cout << "Random negatives: " << random_negs.size() << std::endl;
}

// Test Multimodal
void test_multimodal() {
    std::cout << "\n=== Testing Multimodal Contrastive ===" << std::endl;

    MultimodalContrastive clip(0.07, 2048, 512, 512);

    // Create dummy features
    std::vector<std::vector<double>> image_features(4, std::vector<double>(512));
    std::vector<std::vector<double>> text_features(4, std::vector<double>(512));

    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = 0; j < 512; ++j) {
            image_features[i][j] = (double)rand() / RAND_MAX;
            text_features[i][j] = (double)rand() / RAND_MAX;
        }
    }

    // Compute CLIP loss
    double loss = clip.compute_clip_loss(image_features, text_features);
    std::cout << "CLIP Loss: " << loss << std::endl;

    // Compute retrieval metrics
    auto metrics = clip.compute_retrieval_metrics(image_features, text_features);
    std::cout << "Recall@1: " << metrics.recall_at_1 << std::endl;
    std::cout << "Recall@5: " << metrics.recall_at_5 << std::endl;
    std::cout << "Mean Rank: " << metrics.mean_rank << std::endl;
}

int main() {
    std::cout << "HaLa Contrastive Learning Module Test" << std::endl;
    std::cout << "Version: " << get_version() << std::endl;

    srand(42);

    test_simclr();
    test_moco();
    test_byol();
    test_simsiam();
    test_barlow_twins();
    test_loss_functions();
    test_augmentation();
    test_negative_sampling();
    test_multimodal();

    std::cout << "\n=== All Tests Completed ===" << std::endl;

    return 0;
}
