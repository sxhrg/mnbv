# Quick Reference Guide - Advanced Recommendation Systems

## Model Selection Flowchart

```
Start
  |
  ├─ Need sequential modeling? ──YES──> GRU4Rec, SASRec, BERT4Rec
  |                               NO
  |                               |
  ├─ Have graph structure? ──────YES──> LightGCN, NGCF, PinSage, KGAT
  |                               NO
  |                               |
  ├─ Multiple objectives? ────────YES──> MMoE, PLE, ESMM
  |                               NO
  |                               |
  ├─ Cold start problem? ─────────YES──> Meta-Learning, Transfer, Zero-Shot
  |                               NO
  |                               |
  └─ General CTR/CVR? ────────────────> DeepFM, xDeepFM, DCN, Wide&Deep, DLRM
```

## Quick Start Examples

### 1. CTR Prediction with DeepFM

```cpp
#include "advanced/deep_models.h"

// Configure
DeepFM::Config config;
config.n_fields = 10;
config.n_features = 1000;
config.embed_dim = 16;
config.dnn_layers = {256, 128, 64};
config.learning_rate = 0.001;

// Create and train
DeepFM model(config);
model.train(features, labels, epochs=20, batch_size=256);

// Predict
double ctr = model.predict(user_features);
```

### 2. Sequential Recommendation with SASRec

```cpp
#include "advanced/sequential_models.h"

// Configure
SASRec::Config config;
config.n_items = 10000;
config.embed_dim = 64;
config.n_heads = 2;
config.n_blocks = 2;
config.max_seq_len = 50;

// Create and train
SASRec model(config);
model.train(sequences, targets, epochs=50, batch_size=128);

// Recommend
std::vector<int32_t> user_history = {1, 5, 10, 23, 45};
auto top10 = model.predict_next(user_history, top_k=10);
```

### 3. Graph-based with LightGCN

```cpp
#include "advanced/graph_models.h"

// Configure
LightGCN::Config config;
config.n_users = 5000;
config.n_items = 10000;
config.embed_dim = 64;
config.n_layers = 3;

// Create and train
LightGCN model(config);
model.build_graph(interactions);
model.train(train_edges, neg_samples, epochs=100, batch_size=1024);

// Recommend
auto recommendations = model.recommend(user_id=123, top_k=20);
```

### 4. Multi-Task with MMoE

```cpp
#include "advanced/multitask_models.h"

// Configure
MMoE::Config config;
config.input_dim = 100;
config.n_experts = 8;
config.expert_hidden_dim = 128;
config.n_tasks = 2;  // CTR and CVR
config.tower_layers = {{64, 32}, {64, 32}};

// Create and train
MMoE model(config);
model.train(features, multi_labels, epochs=30, batch_size=512);

// Predict both tasks
auto predictions = model.predict(features);  // [ctr, cvr]
```

### 5. Cold Start with Meta-Learning

```cpp
#include "advanced/coldstart_models.h"

// Configure
MetaLearningRec::Config config;
config.input_dim = 50;
config.embed_dim = 32;
config.hidden_layers = {64, 32};
config.meta_lr = 0.001;
config.task_lr = 0.01;

// Meta-train
MetaLearningRec model(config);
model.meta_train(task_datasets, n_episodes=1000, batch_size=32);

// Adapt to new user with 5 interactions
model.adapt(support_set, support_labels, n_steps=5);
auto predictions = model.predict(query_set);
```

## Model Comparison Matrix

| Model | Training Speed | Inference Speed | Memory | Accuracy | Complexity |
|-------|---------------|-----------------|--------|----------|------------|
| Wide & Deep | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐ | Low |
| DeepFM | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐ | Low |
| xDeepFM | ⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | Medium |
| DCN | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐ | Low |
| AutoInt | ⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | Medium |
| DLRM | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | Medium |
| GRU4Rec | ⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐ | Medium |
| SASRec | ⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | High |
| BERT4Rec | ⭐⭐ | ⭐⭐ | ⭐⭐ | ⭐⭐⭐⭐⭐ | High |
| LightGCN | ⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐ | ⭐⭐⭐⭐⭐ | Medium |
| NGCF | ⭐⭐ | ⭐⭐⭐ | ⭐⭐ | ⭐⭐⭐⭐⭐ | High |
| MMoE | ⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐⭐⭐ | Medium |
| PLE | ⭐⭐⭐ | ⭐⭐⭐ | ⭐⭐ | ⭐⭐⭐⭐⭐ | High |

## Hyperparameter Tuning Guide

### DeepFM
```cpp
// Good starting points
embed_dim: 16-32
dnn_layers: [256, 128, 64] or [512, 256, 128]
learning_rate: 0.001-0.01
l2_reg: 0.0001-0.001
batch_size: 256-1024
```

### SASRec
```cpp
// Good starting points
embed_dim: 64-128
n_heads: 2-4
n_blocks: 2-4
max_seq_len: 50-200
dropout_rate: 0.1-0.3
learning_rate: 0.001
```

### LightGCN
```cpp
// Good starting points
embed_dim: 64-128
n_layers: 2-4
learning_rate: 0.001-0.01
l2_reg: 0.0001
batch_size: 1024-4096
```

### MMoE
```cpp
// Good starting points
n_experts: 4-8
expert_hidden_dim: 128-256
tower_layers: [[64, 32], [64, 32]]
learning_rate: 0.001
task_weights: [1.0, 1.0] (adjust based on importance)
```

## Common Issues and Solutions

### Issue 1: Overfitting
**Symptoms**: High training accuracy, low test accuracy
**Solutions**:
- Increase L2 regularization
- Add dropout (0.1-0.3)
- Reduce model complexity
- Use early stopping
- Increase training data

### Issue 2: Slow Training
**Symptoms**: Training takes too long
**Solutions**:
- Increase batch size
- Use learning rate warmup
- Enable OpenMP parallelization
- Reduce model size
- Use gradient accumulation

### Issue 3: Poor Cold Start Performance
**Symptoms**: Bad recommendations for new users/items
**Solutions**:
- Use content features
- Apply meta-learning
- Implement hybrid approach
- Use popularity-based fallback

### Issue 4: Memory Issues
**Symptoms**: Out of memory errors
**Solutions**:
- Reduce batch size
- Use gradient checkpointing
- Reduce embedding dimensions
- Use sparse tensors
- Enable memory-efficient mode

## Performance Optimization Tips

### 1. Training Optimization
```cpp
// Use larger batch sizes
batch_size = 1024;  // Instead of 32

// Enable parallel processing
#pragma omp parallel for
for (int i = 0; i < n_samples; ++i) {
    // Training loop
}

// Use mixed precision (future)
// model.enable_mixed_precision();
```

### 2. Inference Optimization
```cpp
// Batch predictions
auto predictions = model.batch_predict(features);

// Cache embeddings
model.cache_embeddings();

// Use quantization (future)
// model.quantize(bits=8);
```

### 3. Memory Optimization
```cpp
// Use sparse tensors for sparse features
config.use_sparse_tensors = true;

// Enable gradient checkpointing
config.gradient_checkpointing = true;

// Reduce embedding dimensions
config.embed_dim = 32;  // Instead of 128
```

## Evaluation Metrics

### Ranking Metrics
```cpp
// NDCG@K
double ndcg = evaluate_ndcg(predictions, ground_truth, k=10);

// MRR (Mean Reciprocal Rank)
double mrr = evaluate_mrr(predictions, ground_truth);

// MAP (Mean Average Precision)
double map = evaluate_map(predictions, ground_truth);
```

### Classification Metrics
```cpp
// AUC
double auc = evaluate_auc(scores, labels);

// Accuracy
double acc = evaluate_accuracy(predictions, labels);

// F1 Score
double f1 = evaluate_f1(predictions, labels);
```

### Diversity Metrics
```cpp
// Coverage
double coverage = evaluate_coverage(recommendations, all_items);

// Diversity
double diversity = evaluate_diversity(recommendations, item_features);
```

## Integration Patterns

### Pattern 1: Ensemble
```cpp
// Combine multiple models
double score1 = model1.predict(features);
double score2 = model2.predict(features);
double final_score = 0.6 * score1 + 0.4 * score2;
```

### Pattern 2: Cascade
```cpp
// Use fast model for filtering, slow model for ranking
auto candidates = fast_model.recommend(user_id, top_k=100);
auto final_recs = slow_model.rerank(candidates, top_k=10);
```

### Pattern 3: Hybrid
```cpp
// Combine CF and content-based
double cf_score = cf_model.predict(user_id, item_id);
double content_score = content_model.predict(user_feat, item_feat);
double final_score = alpha * cf_score + (1-alpha) * content_score;
```

## Deployment Checklist

- [ ] Model trained and validated
- [ ] Hyperparameters tuned
- [ ] Performance benchmarked
- [ ] Memory usage profiled
- [ ] Inference latency measured
- [ ] Model serialization tested
- [ ] A/B testing framework ready
- [ ] Monitoring and logging configured
- [ ] Fallback strategy implemented
- [ ] Documentation completed

## Resources

- **Documentation**: See README.md for detailed documentation
- **Examples**: Check examples/ directory for usage examples
- **Tests**: Run tests/ for validation
- **Papers**: See references in README.md

## Support

For issues or questions:
1. Check IMPLEMENTATION_SUMMARY.md
2. Review examples in examples/
3. Open an issue in the main HaLa repository

---

**Last Updated**: 2026-04-23
**Version**: 1.0.0
