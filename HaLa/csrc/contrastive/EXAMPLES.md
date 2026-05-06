# Contrastive Learning Examples

This directory contains practical examples demonstrating the use of the contrastive learning module.

## Examples

### 1. Image Classification with SimCLR

Train a ResNet encoder using SimCLR on unlabeled images, then fine-tune for classification.

```cpp
#include "contrastive/simclr.hpp"
#include "contrastive/augmentation.hpp"

// Initialize SimCLR
hala::contrastive::SimCLR simclr(128, 0.5);
hala::contrastive::DataAugmentation aug;

// Training loop
for (int epoch = 0; epoch < num_epochs; ++epoch) {
    for (auto& batch : dataloader) {
        // Apply two different augmentations
        auto view1 = aug.random_crop(batch, 224, 224);
        view1 = aug.color_jitter(view1, 0.4, 0.4, 0.4, 0.1);
        view1 = aug.gaussian_blur(view1, 5, 1.0);
        
        auto view2 = aug.random_crop(batch, 224, 224);
        view2 = aug.color_jitter(view2, 0.4, 0.4, 0.4, 0.1);
        view2 = aug.random_horizontal_flip(view2, 0.5);
        
        // Forward pass through encoder
        auto emb1 = encoder.forward(view1);
        auto emb2 = encoder.forward(view2);
        
        // Compute loss
        auto result = simclr.train_step(emb1, emb2, projection_matrix);
        
        // Backward pass and optimization
        optimizer.zero_grad();
        result.loss.backward();
        optimizer.step();
    }
}
```

### 2. Video Representation Learning with MoCo

Learn video representations using momentum contrast with temporal augmentations.

```cpp
#include "contrastive/moco.hpp"

// Initialize MoCo
hala::contrastive::MoCoV2 moco(65536, 0.999, 0.2, 128);

// Training loop
for (auto& video_batch : dataloader) {
    // Extract query features (online encoder)
    auto queries = query_encoder.forward(video_batch);
    
    // Extract key features (momentum encoder)
    auto keys = key_encoder.forward(video_batch);
    
    // Compute loss
    double loss = moco.compute_loss(queries, keys);
    
    // Update online encoder
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
    
    // Update momentum encoder
    moco.update_momentum_encoder(key_encoder.parameters(), 
                                 query_encoder.parameters());
    
    // Update memory queue
    moco.enqueue(keys);
}
```

### 3. Self-Supervised Learning with BYOL

Train without negative samples using BYOL.

```cpp
#include "contrastive/byol.hpp"

// Initialize BYOL
hala::contrastive::BYOL byol(0.996, 256, 4096);

// Training loop
for (int step = 0; step < total_steps; ++step) {
    auto batch = dataloader.next();
    
    // Two augmented views
    auto view1 = augment(batch);
    auto view2 = augment(batch);
    
    // Online network
    auto proj1 = online_projector.forward(online_encoder.forward(view1));
    auto pred1 = online_predictor.forward(proj1);
    
    auto proj2 = online_projector.forward(online_encoder.forward(view2));
    auto pred2 = online_predictor.forward(proj2);
    
    // Target network (no gradients)
    auto target1 = target_projector.forward(target_encoder.forward(view1));
    auto target2 = target_projector.forward(target_encoder.forward(view2));
    
    // Compute symmetric loss
    double loss = byol.compute_symmetric_loss(pred1, target2, pred2, target1);
    
    // Update online network
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
    
    // Update target network
    byol.update_target_network(target_encoder.parameters(), 
                               online_encoder.parameters());
    
    // Update momentum with cosine schedule
    byol.update_momentum(step, total_steps);
}
```

### 4. Multimodal Learning (CLIP-style)

Learn joint image-text representations.

```cpp
#include "contrastive/multimodal.hpp"

// Initialize multimodal contrastive learning
hala::contrastive::MultimodalContrastive clip(0.07, 2048, 512, 512);

// Training loop
for (auto& [images, texts] : dataloader) {
    // Encode images and texts
    auto image_features = image_encoder.forward(images);
    auto text_features = text_encoder.forward(texts);
    
    // Project to common space
    auto image_proj = clip.project_image(image_features, image_projection);
    auto text_proj = clip.project_text(text_features, text_projection);
    
    // Compute CLIP loss
    double loss = clip.compute_clip_loss(image_proj, text_proj);
    
    // Optimize both encoders
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
}

// Evaluation: Image-text retrieval
auto metrics = clip.compute_retrieval_metrics(query_images, gallery_texts);
std::cout << "Recall@1: " << metrics.recall_at_1 << std::endl;
std::cout << "Recall@5: " << metrics.recall_at_5 << std::endl;
```

### 5. Hard Negative Mining for Face Recognition

Use triplet loss with hard negative mining.

```cpp
#include "contrastive/contrastive_loss.hpp"
#include "contrastive/negative_sampling.hpp"

// Initialize
hala::contrastive::TripletLoss triplet(1.0, "euclidean");
hala::contrastive::NegativeSampler sampler;

// Training loop
for (auto& batch : dataloader) {
    auto anchors = batch.anchors;
    auto positives = batch.positives;
    auto candidates = batch.candidates;
    
    // Extract embeddings
    auto anchor_emb = encoder.forward(anchors);
    auto positive_emb = encoder.forward(positives);
    auto candidate_emb = encoder.forward(candidates);
    
    // Hard negative mining
    std::vector<std::vector<double>> hard_negatives;
    for (size_t i = 0; i < anchor_emb.size(); ++i) {
        auto negs = sampler.hard_negative_mining(
            anchor_emb[i], candidate_emb, 1, true);
        hard_negatives.push_back(negs[0]);
    }
    
    // Compute triplet loss
    double loss = triplet.compute(anchor_emb, positive_emb, hard_negatives);
    
    // Optimize
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
}
```

### 6. Supervised Contrastive Learning

Leverage labels for better representations.

```cpp
#include "contrastive/contrastive_loss.hpp"

// Initialize
hala::contrastive::SupervisedContrastiveLoss sup_con(0.07);

// Training loop
for (auto& [images, labels] : dataloader) {
    // Apply augmentations
    auto aug_images1 = augment(images);
    auto aug_images2 = augment(images);
    
    // Extract embeddings
    auto emb1 = encoder.forward(aug_images1);
    auto emb2 = encoder.forward(aug_images2);
    
    // Concatenate embeddings and labels
    auto all_embeddings = concatenate(emb1, emb2);
    auto all_labels = concatenate(labels, labels);
    
    // Compute supervised contrastive loss
    double loss = sup_con.compute(all_embeddings, all_labels);
    
    // Optimize
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
}
```

### 7. Barlow Twins for High-Dimensional Projections

Learn through redundancy reduction.

```cpp
#include "contrastive/barlow_twins.hpp"

// Initialize with high-dimensional projections
hala::contrastive::BarlowTwins barlow(0.005, 8192);

// Training loop
for (auto& batch : dataloader) {
    // Two augmented views
    auto view1 = augment(batch);
    auto view2 = augment(batch);
    
    // Forward through encoder and projector
    auto z1 = projector.forward(encoder.forward(view1));
    auto z2 = projector.forward(encoder.forward(view2));
    
    // Compute Barlow Twins loss
    double loss = barlow.compute_loss(z1, z2);
    
    // Optimize
    optimizer.zero_grad();
    loss.backward();
    optimizer.step();
}
```

### 8. Data Augmentation Pipeline

Create a comprehensive augmentation pipeline.

```cpp
#include "contrastive/augmentation.hpp"

hala::contrastive::DataAugmentation aug;

// Define augmentation pipeline
auto augment_image = [&](const auto& image) {
    // Random crop
    auto img = aug.random_crop(image, 224, 224);
    
    // Color jitter (80% probability)
    if (rand() % 100 < 80) {
        img = aug.color_jitter(img, 0.4, 0.4, 0.4, 0.1);
    }
    
    // Gaussian blur (50% probability)
    if (rand() % 100 < 50) {
        img = aug.gaussian_blur(img, 5, 1.0);
    }
    
    // Horizontal flip (50% probability)
    img = aug.random_horizontal_flip(img, 0.5);
    
    // Grayscale (20% probability)
    img = aug.random_grayscale(img, 0.2);
    
    return img;
};

// Use in training
for (auto& batch : dataloader) {
    auto view1 = augment_image(batch);
    auto view2 = augment_image(batch);
    // ... continue with contrastive learning
}
```

## Python Examples

### SimCLR in Python

```python
from contrastive_bindings import SimCLR
import numpy as np

# Initialize
simclr = SimCLR(projection_dim=128, temperature=0.5)

# Training loop
for epoch in range(num_epochs):
    for batch in dataloader:
        # Get two augmented views
        view1 = augment(batch)
        view2 = augment(batch)
        
        # Extract embeddings
        emb1 = encoder(view1)
        emb2 = encoder(view2)
        
        # Compute loss
        loss = simclr.compute_loss(emb1, emb2)
        
        # Backward pass
        loss.backward()
        optimizer.step()
```

### CLIP in Python

```python
from contrastive_bindings import MultimodalContrastive

# Initialize
clip = MultimodalContrastive(temperature=0.07)

# Training
for images, texts in dataloader:
    image_features = image_encoder(images)
    text_features = text_encoder(texts)
    
    loss = clip.compute_clip_loss(image_features, text_features)
    loss.backward()
    optimizer.step()

# Evaluation
metrics = clip.compute_retrieval_metrics(query_features, gallery_features)
print(f"Recall@1: {metrics['recall_at_1']:.4f}")
```

## Tips and Best Practices

1. **Batch Size**: Use large batches (256-4096) for better performance
2. **Temperature**: Lower temperature (0.07-0.1) for harder negatives
3. **Augmentations**: Strong augmentations are crucial for contrastive learning
4. **Projection Head**: Use MLP projection head, discard after pre-training
5. **Learning Rate**: Use cosine learning rate schedule with warmup
6. **Momentum**: For MoCo/BYOL, use high momentum (0.99-0.999)

## Performance Benchmarks

Typical results on ImageNet-1K (linear evaluation):

- SimCLR: ~69% top-1 accuracy
- MoCo v2: ~71% top-1 accuracy
- BYOL: ~74% top-1 accuracy
- SimSiam: ~71% top-1 accuracy
- Barlow Twins: ~73% top-1 accuracy

## References

See README.md for paper references and detailed documentation.
