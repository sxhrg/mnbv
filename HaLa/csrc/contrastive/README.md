# Contrastive Learning Module

Complete implementation of contrastive learning methods for self-supervised representation learning.

## Overview

This module provides state-of-the-art contrastive learning frameworks, loss functions, and utilities for learning robust representations from unlabeled data.

## Components

### 1. Contrastive Learning Frameworks

#### SimCLR (Simple Framework for Contrastive Learning)
- **File**: `simclr.hpp`
- **Features**:
  - Projection head for dimensionality reduction
  - NT-Xent loss computation
  - L2 normalization
  - Training step implementation
- **Usage**: Image representation learning with data augmentation

#### MoCo (Momentum Contrast)
- **File**: `moco.hpp`
- **Versions**: v1, v2, v3
- **Features**:
  - Memory queue for negative samples
  - Momentum encoder updates
  - MLP projection head (v2)
  - Symmetric loss (v3)
- **Usage**: Large-scale contrastive learning with memory bank

#### BYOL (Bootstrap Your Own Latent)
- **File**: `byol.hpp`
- **Features**:
  - Online and target networks
  - Exponential moving average updates
  - Predictor network
  - No negative samples required
- **Usage**: Self-supervised learning without negatives

#### SimSiam (Simple Siamese Networks)
- **File**: `simsiam.hpp`
- **Features**:
  - Siamese architecture
  - Stop-gradient operation
  - Negative cosine similarity loss
  - No momentum encoder
- **Usage**: Simplified self-supervised learning

#### Barlow Twins
- **File**: `barlow_twins.hpp`
- **Features**:
  - Cross-correlation matrix computation
  - Redundancy reduction
  - Invariance term
  - Batch normalization
- **Usage**: Learning through redundancy reduction

### 2. Loss Functions

#### NT-Xent Loss (Normalized Temperature-scaled Cross Entropy)
- Temperature scaling
- Cosine similarity
- In-batch negatives
- Symmetric formulation

#### InfoNCE Loss
- Contrastive predictive coding
- Flexible negative sampling
- Temperature parameter
- Query-key matching

#### Triplet Loss
- Anchor-positive-negative triplets
- Margin-based learning
- Euclidean/cosine distance
- Hard negative mining support

#### N-pair Loss
- Multiple negatives per anchor
- Efficient batch computation
- Temperature scaling
- Generalization of triplet loss

#### Supervised Contrastive Loss
- Label-aware contrastive learning
- Multiple positives per class
- Improved classification
- Semi-supervised learning support

### 3. Negative Sampling Strategies

#### In-batch Negatives
- Use other samples in batch as negatives
- Memory efficient
- Simple implementation
- Effective for large batches

#### Memory Bank
- Store historical embeddings
- Fixed capacity queue
- Random sampling
- Consistent negatives

#### Momentum Encoder
- Slowly updated encoder
- Consistent key representations
- Exponential moving average
- Used in MoCo

#### Hard Negative Mining
- Select most confusing negatives
- Semi-hard negatives for triplet loss
- Similarity-based selection
- Improved convergence

### 4. Data Augmentation

#### Image Augmentations
- **Random Crop**: Spatial invariance
- **Color Jitter**: Brightness, contrast, saturation
- **Gaussian Blur**: Texture invariance
- **Horizontal Flip**: Geometric invariance
- **Random Grayscale**: Color invariance

#### Advanced Augmentations
- **Mixup**: Linear interpolation of samples
- **CutMix**: Spatial mixing of images
- **AutoAugment**: Learned augmentation policies

### 5. Multimodal Contrastive Learning

#### CLIP-style Learning
- Image-text contrastive learning
- Dual encoder architecture
- Symmetric loss
- Zero-shot transfer

#### Video-Text Contrastive
- Temporal aggregation
- Frame-level features
- Attention pooling
- Video understanding

#### Audio-Visual Contrastive
- Cross-modal learning
- Audio-visual correspondence
- Synchronized features
- Multimodal fusion

## Architecture

```
contrastive/
├── contrastive.hpp              # Main header
├── contrastive_loss.hpp         # Loss functions
├── simclr.hpp                   # SimCLR framework
├── moco.hpp                     # MoCo v1/v2/v3
├── byol.hpp                     # BYOL framework
├── simsiam.hpp                  # SimSiam framework
├── barlow_twins.hpp             # Barlow Twins
├── augmentation.hpp             # Data augmentation
├── negative_sampling.hpp        # Negative sampling strategies
└── multimodal.hpp               # Multimodal contrastive learning
```

## Usage Examples

### SimCLR Training
```cpp
#include "contrastive/simclr.hpp"

hala::contrastive::SimCLR simclr(128, 0.5);  // projection_dim, temperature

// Initialize projection matrix
auto proj_matrix = simclr.initialize_projection(2048, 128);

// Train step
auto result = simclr.train_step(view1, view2, proj_matrix);
double loss = result.loss;
```

### MoCo Training
```cpp
#include "contrastive/moco.hpp"

hala::contrastive::MoCo moco(65536, 0.999, 0.07);  // queue_size, momentum, temperature

// Compute loss with memory queue
double loss = moco.compute_loss(queries, keys);

// Update memory queue
moco.enqueue(keys);

// Update momentum encoder
moco.update_momentum_encoder(momentum_params, query_params);
```

### BYOL Training
```cpp
#include "contrastive/byol.hpp"

hala::contrastive::BYOL byol(0.996, 256, 4096);

// Compute symmetric loss
double loss = byol.compute_symmetric_loss(pred1, target2, pred2, target1);

// Update target network
byol.update_target_network(target_params, online_params);

// Update momentum (cosine schedule)
byol.update_momentum(current_step, total_steps);
```

### Data Augmentation
```cpp
#include "contrastive/augmentation.hpp"

hala::contrastive::DataAugmentation aug;

// Apply augmentations
auto cropped = aug.random_crop(image, 224, 224);
auto jittered = aug.color_jitter(image, 0.4, 0.4, 0.4, 0.1);
auto blurred = aug.gaussian_blur(image, 5, 1.0);
auto flipped = aug.random_horizontal_flip(image, 0.5);

// Advanced augmentations
auto mixup_result = aug.mixup(data1, data2, 1.0);
auto cutmix_result = aug.cutmix(image1, image2, 1.0);
```

### Negative Sampling
```cpp
#include "contrastive/negative_sampling.hpp"

hala::contrastive::NegativeSampler sampler;

// In-batch negatives
auto negatives = sampler.in_batch_negatives(batch, anchor_idx);

// Hard negative mining
auto hard_negs = sampler.hard_negative_mining(anchor, candidates, 10, true);

// Memory bank
hala::contrastive::MemoryBank memory(65536);
memory.add(samples);
auto random_negs = memory.get_random(100);
```

### Multimodal Learning
```cpp
#include "contrastive/multimodal.hpp"

hala::contrastive::MultimodalContrastive clip(0.07, 2048, 512, 512);

// Compute CLIP loss
double loss = clip.compute_clip_loss(image_features, text_features);

// Compute retrieval metrics
auto metrics = clip.compute_retrieval_metrics(queries, gallery);
std::cout << "Recall@1: " << metrics.recall_at_1 << std::endl;
```

## Key Features

### 1. Comprehensive Framework Support
- SimCLR, MoCo (v1/v2/v3), BYOL, SimSiam, Barlow Twins
- State-of-the-art methods
- Flexible architecture
- Easy to extend

### 2. Multiple Loss Functions
- NT-Xent, InfoNCE, Triplet, N-pair
- Supervised contrastive loss
- Temperature scaling
- Efficient computation

### 3. Advanced Negative Sampling
- In-batch negatives
- Memory bank
- Hard negative mining
- Momentum encoder

### 4. Rich Data Augmentation
- Standard image augmentations
- Mixup and CutMix
- Configurable parameters
- Composition support

### 5. Multimodal Support
- Image-text (CLIP)
- Video-text
- Audio-visual
- Cross-modal retrieval

## Performance Considerations

### Memory Efficiency
- Memory bank with fixed capacity
- Queue-based storage
- Efficient negative sampling
- Batch processing

### Computational Efficiency
- Vectorized operations
- In-batch negatives
- Momentum updates
- Cached computations

### Scalability
- Large batch support
- Distributed training ready
- Memory bank for large-scale learning
- Efficient similarity computation

## Best Practices

### 1. Choosing a Framework
- **SimCLR**: Simple, effective, requires large batches
- **MoCo**: Memory efficient, consistent negatives
- **BYOL**: No negatives needed, stable training
- **SimSiam**: Simplest, no momentum or negatives
- **Barlow Twins**: Redundancy reduction, high-dimensional projections

### 2. Hyperparameter Tuning
- **Temperature**: 0.07-0.5 (lower for harder negatives)
- **Projection dim**: 128-8192 (higher for Barlow Twins)
- **Momentum**: 0.99-0.999 (for MoCo, BYOL)
- **Batch size**: 256-4096 (larger is better)

### 3. Data Augmentation
- Use strong augmentations (crop, color jitter, blur)
- Compose multiple augmentations
- Adjust strength based on dataset
- Consider domain-specific augmentations

### 4. Negative Sampling
- Use in-batch negatives for simplicity
- Add memory bank for more negatives
- Consider hard negative mining for difficult tasks
- Balance positive and negative samples

## Integration with Deep Learning

This module integrates with:
- Neural network layers (core/nn/)
- Optimization algorithms (optim/)
- Data loading (datasets/)
- Distributed training (distributed/)

## References

1. **SimCLR**: Chen et al., "A Simple Framework for Contrastive Learning of Visual Representations", ICML 2020
2. **MoCo**: He et al., "Momentum Contrast for Unsupervised Visual Representation Learning", CVPR 2020
3. **BYOL**: Grill et al., "Bootstrap Your Own Latent", NeurIPS 2020
4. **SimSiam**: Chen & He, "Exploring Simple Siamese Representation Learning", CVPR 2021
5. **Barlow Twins**: Zbontar et al., "Barlow Twins: Self-Supervised Learning via Redundancy Reduction", ICML 2021

## Future Extensions

- SwAV (Swapped Assignment Views)
- DINO (Self-Distillation with No Labels)
- VICReg (Variance-Invariance-Covariance Regularization)
- Contrastive learning for graphs
- Multi-view contrastive learning
- Temporal contrastive learning

## License

Part of the HaLa project.
