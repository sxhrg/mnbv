# Advanced Recommendation System Modules

This directory contains state-of-the-art recommendation algorithms implemented in C++ for high-performance inference and training.

## Overview

The advanced recommendation system includes the following categories:

### 1. Deep Learning Models (`deep_models.h/cpp`)

#### Wide & Deep Learning
- Combines memorization (wide component) and generalization (deep component)
- Suitable for large-scale recommendation with both sparse and dense features
- **Use case**: App recommendations, ad click prediction

#### DeepFM
- Integrates Factorization Machines with deep neural networks
- Automatically learns feature interactions
- **Use case**: CTR prediction, conversion rate estimation

#### xDeepFM
- Compressed Interaction Network (CIN) for explicit feature interactions
- Combines implicit and explicit feature learning
- **Use case**: E-commerce recommendations, sponsored search

#### DCN (Deep & Cross Network)
- Efficient cross feature learning at each layer
- Reduces manual feature engineering
- **Use case**: Display advertising, content recommendation

#### AutoInt
- Automatic feature interaction using multi-head self-attention
- Learns arbitrary-order feature interactions
- **Use case**: Financial services, insurance recommendations

#### FiBiNET
- Feature Importance and Bilinear feature Interaction Network
- Uses SENET for dynamic feature importance
- **Use case**: Video recommendations, news feed ranking

#### DLRM (Deep Learning Recommendation Model)
- Facebook's production recommendation model
- Efficient handling of categorical features
- **Use case**: Large-scale industrial recommendations

### 2. Sequential Models (`sequential_models.h/cpp`)

#### GRU4Rec
- Session-based recommendations using GRU
- Handles variable-length sequences
- **Use case**: E-commerce session recommendations, music playlists

#### Caser
- Convolutional Sequence Embedding Recommendation
- Uses CNN to capture sequential patterns
- **Use case**: Next-item prediction, sequential pattern mining

#### SASRec
- Self-Attentive Sequential Recommendation
- Transformer-based architecture for sequences
- **Use case**: Video streaming, article recommendations

#### BERT4Rec
- Bidirectional sequential recommendation
- Masked item prediction for better representation
- **Use case**: Long-term user behavior modeling

#### BST (Behavior Sequence Transformer)
- Combines user behavior sequences with target items
- Target-aware attention mechanism
- **Use case**: E-commerce CTR prediction, ad ranking

### 3. Graph-Based Models (`graph_models.h/cpp`)

#### PinSage
- Graph Convolutional Network for Pinterest
- Efficient neighbor sampling and aggregation
- **Use case**: Visual discovery, similar item recommendations

#### LightGCN
- Simplified and efficient graph convolution
- Removes feature transformation and nonlinear activation
- **Use case**: Social recommendations, collaborative filtering

#### NGCF (Neural Graph Collaborative Filtering)
- Explicitly models high-order connectivity
- Propagates embeddings through user-item graph
- **Use case**: Implicit feedback recommendations

#### KGAT (Knowledge Graph Attention Network)
- Leverages knowledge graphs for recommendations
- Attention-based neighbor aggregation
- **Use case**: Explainable recommendations, cross-domain recommendations

### 4. Multi-Task Learning (`multitask_models.h/cpp`)

#### MMoE (Multi-gate Mixture-of-Experts)
- Multiple expert networks with task-specific gates
- Handles task conflicts effectively
- **Use case**: CTR + CVR prediction, multi-objective optimization

#### PLE (Progressive Layered Extraction)
- Separates shared and task-specific experts
- Better task separation than MMoE
- **Use case**: Complex multi-task scenarios

#### ESMM (Entire Space Multi-Task Model)
- Jointly models CTR and CVR
- Solves sample selection bias and data sparsity
- **Use case**: Conversion rate prediction, post-click behavior

### 5. Cold Start Solutions (`coldstart_models.h/cpp`)

#### Meta-Learning for Recommendations
- MAML-based approach for fast adaptation
- Few-shot learning for new users/items
- **Use case**: New user onboarding, new product launches

#### Transfer Learning
- Transfers knowledge from source to target domain
- Domain adaptation techniques
- **Use case**: Cross-domain recommendations, market expansion

#### Zero-Shot Recommendations
- Recommends items never seen during training
- Uses content and semantic features
- **Use case**: New item recommendations, long-tail items

## Architecture

```
advanced/
├── deep_models.h/cpp          # Deep learning recommendation models
├── sequential_models.h/cpp    # Sequential recommendation models
├── graph_models.h/cpp         # Graph-based recommendation models
├── multitask_models.h/cpp     # Multi-task learning models
├── coldstart_models.h/cpp     # Cold start solutions
├── CMakeLists.txt             # Build configuration
└── README.md                  # This file
```

## Building

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### Build Options

- `BUILD_RECSYS_EXAMPLES=ON`: Build example programs
- `BUILD_RECSYS_TESTS=ON`: Build unit tests
- `CMAKE_BUILD_TYPE=Release`: Optimized build

## Usage Examples

### Wide & Deep

```cpp
#include "deep_models.h"

using namespace hala::recsys;

// Configure model
WideAndDeep::Config config;
config.n_wide_features = 100;
config.n_deep_features = 50;
config.embed_dim = 32;
config.deep_layers = {256, 128, 64};
config.learning_rate = 0.001;

// Create model
WideAndDeep model(config);

// Train
model.train(wide_features, deep_features, labels, epochs, batch_size);

// Predict
double score = model.predict(wide_feat, deep_feat);
```

### GRU4Rec

```cpp
#include "sequential_models.h"

using namespace hala::recsys;

// Configure model
GRU4Rec::Config config;
config.n_items = 10000;
config.embed_dim = 64;
config.hidden_dim = 128;
config.n_layers = 2;
config.learning_rate = 0.001;

// Create model
GRU4Rec model(config);

// Train
model.train(sessions, labels, epochs, batch_size);

// Predict next items
std::vector<int32_t> session = {1, 5, 10, 23};
auto recommendations = model.predict_next(session, top_k=10);
```

### LightGCN

```cpp
#include "graph_models.h"

using namespace hala::recsys;

// Configure model
LightGCN::Config config;
config.n_users = 5000;
config.n_items = 10000;
config.embed_dim = 64;
config.n_layers = 3;
config.learning_rate = 0.001;

// Create model
LightGCN model(config);

// Build graph
model.build_graph(user_item_interactions);

// Train
model.train(train_edges, negative_samples, epochs, batch_size);

// Recommend
auto recommendations = model.recommend(user_id, top_k=20);
```

### MMoE

```cpp
#include "multitask_models.h"

using namespace hala::recsys;

// Configure model
MMoE::Config config;
config.input_dim = 100;
config.n_experts = 8;
config.expert_hidden_dim = 128;
config.n_tasks = 2;
config.tower_layers = {{64, 32}, {64, 32}};
config.learning_rate = 0.001;

// Create model
MMoE model(config);

// Train on multiple tasks
model.train(features, labels, epochs, batch_size);

// Predict all tasks
auto predictions = model.predict(features);
```

### Meta-Learning for Cold Start

```cpp
#include "coldstart_models.h"

using namespace hala::recsys;

// Configure model
MetaLearningRec::Config config;
config.input_dim = 50;
config.embed_dim = 32;
config.hidden_layers = {64, 32};
config.meta_lr = 0.001;
config.task_lr = 0.01;
config.n_inner_steps = 5;

// Create model
MetaLearningRec model(config);

// Meta-train on multiple tasks
model.meta_train(task_datasets, n_episodes, batch_size);

// Fast adaptation to new user
model.adapt(support_set, support_labels, n_steps=5);

// Predict
auto predictions = model.predict(query_set);
```

## Performance Optimization

### 1. Parallelization
- OpenMP support for multi-threaded training
- Batch processing for inference

### 2. Memory Efficiency
- Sparse tensor support
- Gradient checkpointing for large models

### 3. Hardware Acceleration
- SIMD vectorization
- Optional GPU support (CUDA)

### 4. Model Compression
- Quantization (INT8, FP16)
- Knowledge distillation
- Pruning

## Model Selection Guide

| Scenario | Recommended Model | Reason |
|----------|------------------|---------|
| CTR Prediction | DeepFM, xDeepFM | Automatic feature interaction |
| Sequential Behavior | SASRec, BERT4Rec | Transformer-based sequence modeling |
| Social Network | LightGCN, NGCF | Graph structure exploitation |
| Multi-Objective | MMoE, PLE | Task-specific expert networks |
| New Users | Meta-Learning, Transfer Learning | Fast adaptation |
| New Items | Zero-Shot, Content-Based | Feature-based recommendations |
| Large-Scale | DLRM, Wide & Deep | Efficient categorical handling |
| Session-Based | GRU4Rec, Caser | Short-term pattern capture |

## Evaluation Metrics

All models support standard recommendation metrics:

- **Ranking Metrics**: NDCG@K, MRR, MAP
- **Classification Metrics**: AUC, Accuracy, F1
- **Regression Metrics**: RMSE, MAE
- **Diversity Metrics**: Coverage, Diversity, Novelty

## Integration with Existing System

These advanced modules integrate seamlessly with the base recommendation system:

```cpp
// Use with existing HaLa infrastructure
#include "hala_recsys.h"
#include "advanced/deep_models.h"

// Combine traditional and deep models
hala_svd_t* cf_model = hala_svd_fit(ratings, n_factors, lr, reg, max_iter);
WideAndDeep deep_model(config);

// Ensemble predictions
double cf_score = hala_svd_predict_rating(cf_model, user_id, item_id);
double deep_score = deep_model.predict(wide_feat, deep_feat);
double final_score = 0.5 * cf_score + 0.5 * deep_score;
```

## References

1. **Wide & Deep**: Cheng et al. "Wide & Deep Learning for Recommender Systems" (2016)
2. **DeepFM**: Guo et al. "DeepFM: A Factorization-Machine based Neural Network" (2017)
3. **xDeepFM**: Lian et al. "xDeepFM: Combining Explicit and Implicit Feature Interactions" (2018)
4. **DCN**: Wang et al. "Deep & Cross Network for Ad Click Predictions" (2017)
5. **GRU4Rec**: Hidasi et al. "Session-based Recommendations with RNNs" (2016)
6. **SASRec**: Kang et al. "Self-Attentive Sequential Recommendation" (2018)
7. **BERT4Rec**: Sun et al. "BERT4Rec: Sequential Recommendation with BERT" (2019)
8. **LightGCN**: He et al. "LightGCN: Simplifying and Powering Graph Convolution" (2020)
9. **NGCF**: Wang et al. "Neural Graph Collaborative Filtering" (2019)
10. **MMoE**: Ma et al. "Modeling Task Relationships in Multi-task Learning" (2018)
11. **PLE**: Tang et al. "Progressive Layered Extraction" (2020)
12. **ESMM**: Ma et al. "Entire Space Multi-Task Model" (2018)

## License

Part of the HaLa project. See main project LICENSE for details.

## Contributing

Contributions are welcome! Please ensure:
- Code follows C++17 standards
- Includes unit tests
- Documentation is updated
- Performance benchmarks are provided

## Contact

For questions or issues, please open an issue in the main HaLa repository.
