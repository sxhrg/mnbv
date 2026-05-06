# Neural Architecture Search (NAS) Module

Complete implementation of Neural Architecture Search for the HaLa project.

## Overview

This module provides a comprehensive NAS framework with support for:
- Multiple search spaces (cell-based, macro, hierarchical, differentiable, compound)
- Various search strategies (random, evolutionary, RL, Bayesian, gradient-based)
- State-of-the-art NAS algorithms (NASNet, ENAS, DARTS, ProxylessNAS, FBNet, Once-for-All, AutoML-Zero)
- Performance estimation techniques (early stopping, weight sharing, predictors, zero-cost proxies)
- Hardware-aware optimization (latency, energy, memory, FLOPs constraints)

## Directory Structure

```
nas/
├── nas_core.h              # Core NAS data structures and APIs
├── nas_core.cpp            # Core implementation
├── nas_algorithms.h        # NAS algorithm interfaces
├── nas_darts.cpp          # DARTS, ENAS, NASNet implementations
├── nas_proxyless.cpp      # ProxylessNAS and FBNet implementations
├── nas_ofa.cpp            # Once-for-All and AutoML-Zero implementations
├── examples/
│   └── nas_example.cpp    # Usage examples
└── tests/
    └── test_nas.cpp       # Unit tests
```

## Features

### Search Spaces

1. **Cell-based Search Space**
   - Define reusable cells (normal and reduction)
   - Stack cells to form complete architectures
   - Used in NASNet, ENAS, DARTS

2. **Macro Architecture Search Space**
   - Search over entire network topology
   - Layer types, connections, skip paths

3. **Hierarchical Search Space**
   - Multi-level search (cell, block, network)
   - Compositional architecture design

4. **Differentiable Search Space**
   - Continuous relaxation of discrete choices
   - Enables gradient-based optimization
   - Used in DARTS, ProxylessNAS, FBNet

5. **Compound Search Space**
   - Multiple dimensions (depth, width, kernel size)
   - Used in Once-for-All networks

### Search Strategies

1. **Random Search**
   - Baseline method
   - Sample architectures uniformly

2. **Evolutionary Algorithm**
   - Population-based search
   - Mutation and crossover operators
   - Tournament selection with elitism

3. **Reinforcement Learning**
   - Controller network generates architectures
   - Policy gradient optimization (REINFORCE)
   - Used in NASNet, ENAS

4. **Bayesian Optimization**
   - Gaussian process surrogate model
   - Acquisition functions (EI, UCB, PI)
   - Sample-efficient search

5. **Gradient-based Optimization**
   - Differentiable architecture parameters
   - Bi-level optimization
   - Used in DARTS, ProxylessNAS, FBNet

### NAS Algorithms

#### 1. NASNet
```cpp
hala_nasnet_config_t config = {
    .num_cells = 8,
    .num_nodes_per_cell = 5,
    .num_blocks = 5,
    .initial_channels = 32,
    .dropout_rate = 0.2,
    .use_auxiliary_head = true,
    .auxiliary_weight = 0.4
};

hala_nasnet_t* nasnet = hala_nasnet_create(&config);
hala_nas_architecture_t* arch = hala_nasnet_search(
    nasnet, train_data, train_labels, val_data, val_labels, 2000
);
```

#### 2. ENAS (Efficient NAS)
```cpp
hala_enas_config_t config = {
    .num_layers = 12,
    .num_nodes_per_layer = 4,
    .controller_hidden_size = 128,
    .controller_lr = 0.001,
    .shared_lr = 0.025,
    .child_train_steps = 50,
    .controller_train_steps = 10
};

hala_enas_t* enas = hala_enas_create(&config);
hala_nas_architecture_t* arch = hala_enas_search(
    enas, train_data, train_labels, val_data, val_labels, 100
);
```

#### 3. DARTS (Differentiable Architecture Search)
```cpp
hala_darts_config_t config = {
    .num_cells = 8,
    .num_nodes_per_cell = 4,
    .num_layers = 20,
    .initial_channels = 16,
    .arch_learning_rate = 3e-4,
    .weight_learning_rate = 0.025,
    .warmup_epochs = 15,
    .search_epochs = 50,
    .use_second_order = false
};

hala_darts_t* darts = hala_darts_create(&config);
hala_nas_architecture_t* arch = hala_darts_search(
    darts, train_data, train_labels, val_data, val_labels
);
```

#### 4. ProxylessNAS
```cpp
hala_nas_hardware_constraints_t constraints = {
    .max_latency_ms = 50.0,
    .max_energy_mj = 100.0,
    .max_memory_mb = 100,
    .max_flops = 600000000,
    .target_device = "mobile"
};

hala_proxylessnas_config_t config = {
    .num_blocks = 20,
    .initial_channels = 32,
    .arch_learning_rate = 1e-3,
    .weight_learning_rate = 0.025,
    .hw_constraints = &constraints,
    .latency_weight = 0.1
};

hala_proxylessnas_t* proxyless = hala_proxylessnas_create(&config);
hala_nas_architecture_t* arch = hala_proxylessnas_search(
    proxyless, train_data, train_labels, val_data, val_labels
);
```

#### 5. FBNet
```cpp
hala_fbnet_config_t config = {
    .num_blocks = 20,
    .initial_channels = 32,
    .arch_learning_rate = 1e-3,
    .temperature = 5.0,
    .temperature_decay = 0.956,
    .hw_constraints = &constraints,
    .latency_weight = 0.1
};

hala_fbnet_t* fbnet = hala_fbnet_create(&config);
hala_nas_architecture_t* arch = hala_fbnet_search(
    fbnet, train_data, train_labels, val_data, val_labels
);
```

#### 6. Once-for-All
```cpp
hala_ofa_config_t config = {
    .max_depth = 20,
    .max_width = 256,
    .max_kernel_size = 7,
    .max_expand_ratio = 6,
    .num_subnets_per_step = 4,
    .progressive_shrinking_steps = 4
};

hala_ofa_t* ofa = hala_ofa_create(&config);

// Train supernet once
hala_ofa_train_supernet(ofa, train_data, train_labels, 200);

// Search for specialized subnets
hala_nas_architecture_t* subnet = hala_ofa_search_subnet(
    ofa, &constraints, val_data, val_labels
);
```

#### 7. AutoML-Zero
```cpp
hala_automl_zero_config_t config = {
    .population_size = 100,
    .num_generations = 1000,
    .max_ops_per_function = 20,
    .mutation_rate = 0.1,
    .tournament_size = 5
};

hala_automl_zero_t* automl = hala_automl_zero_create(&config);
hala_automl_algorithm_t* algorithm = hala_automl_zero_search(
    automl, train_data, train_labels, val_data, val_labels
);
```

### Performance Estimation

#### 1. Full Training
```cpp
hala_nas_estimator_t* estimator = hala_nas_estimator_create(
    HALA_NAS_ESTIMATOR_FULL_TRAIN, NULL
);
```

#### 2. Early Stopping
```cpp
hala_nas_early_stop_config_t config = {
    .max_epochs = 50,
    .early_stop_patience = 5,
    .early_stop_threshold = 0.001
};

hala_nas_estimator_t* estimator = hala_nas_estimator_create(
    HALA_NAS_ESTIMATOR_EARLY_STOP, &config
);
```

#### 3. Weight Sharing
```cpp
hala_nas_weight_sharing_config_t config = {
    .share_weights = true,
    .supernet_epochs = 100,
    .subnet_epochs = 10,
    .dropout_rate = 0.2
};

hala_nas_estimator_t* estimator = hala_nas_estimator_create(
    HALA_NAS_ESTIMATOR_WEIGHT_SHARING, &config
);
```

#### 4. Performance Predictor
```cpp
hala_nas_predictor_config_t config = {
    .predictor_type = "GCN",
    .hidden_dim = 128,
    .num_layers = 3,
    .num_train_samples = 1000
};

hala_nas_estimator_t* estimator = hala_nas_estimator_create(
    HALA_NAS_ESTIMATOR_PREDICTOR, &config
);
```

#### 5. Zero-Cost Proxies
```cpp
hala_nas_zero_cost_config_t config = {
    .proxy_metric = "grad_norm",  // or "jacob_cov", "snip", "synflow"
    .num_samples = 100,
    .normalize = true
};

hala_nas_estimator_t* estimator = hala_nas_estimator_create(
    HALA_NAS_ESTIMATOR_ZERO_COST, &config
);
```

### Hardware-Aware Optimization

#### Measure Hardware Metrics
```cpp
int32_t input_shape[] = {1, 3, 224, 224};
hala_nas_hardware_metrics_t* metrics = hala_nas_measure_hardware_metrics(
    arch, input_shape, 4, "mobile"
);

printf("FLOPs: %ld\n", metrics->flops);
printf("Parameters: %ld\n", metrics->params);
printf("Latency: %.2f ms\n", metrics->latency_ms);
printf("Energy: %.2f mJ\n", metrics->energy_mj);
printf("Memory: %zu MB\n", metrics->memory_mb);
```

#### Check Constraints
```cpp
hala_nas_hardware_constraints_t constraints = {
    .max_latency_ms = 50.0,
    .max_energy_mj = 100.0,
    .max_memory_mb = 100,
    .max_flops = 600000000,
    .target_device = "mobile"
};

bool satisfies = hala_nas_check_hardware_constraints(metrics, &constraints);
```

#### Multi-Objective Optimization
```cpp
double score = hala_nas_compute_multi_objective_score(
    accuracy,           // 0.92
    metrics,
    &constraints,
    0.7,               // accuracy weight
    0.1,               // latency weight
    0.1,               // energy weight
    0.1                // memory weight
);
```

## Building

Add to your CMakeLists.txt:

```cmake
add_library(hala_nas
    nas/nas_core.cpp
    nas/nas_darts.cpp
    nas/nas_proxyless.cpp
    nas/nas_ofa.cpp
)

target_link_libraries(hala_nas
    hala_autograd
    hala_nn
)
```

## Examples

See `examples/nas_example.cpp` for complete usage examples:

```bash
# Compile examples
g++ -o nas_example examples/nas_example.cpp nas_core.cpp nas_darts.cpp \
    nas_proxyless.cpp nas_ofa.cpp -I.. -lm

# Run examples
./nas_example
```

## Testing

Run unit tests:

```bash
# Compile tests
g++ -o test_nas tests/test_nas.cpp nas_core.cpp nas_darts.cpp \
    nas_proxyless.cpp nas_ofa.cpp -I.. -lm

# Run tests
./test_nas
```

## References

1. **NASNet**: Zoph et al. "Learning Transferable Architectures for Scalable Image Recognition" (CVPR 2018)
2. **ENAS**: Pham et al. "Efficient Neural Architecture Search via Parameter Sharing" (ICML 2018)
3. **DARTS**: Liu et al. "DARTS: Differentiable Architecture Search" (ICLR 2019)
4. **ProxylessNAS**: Cai et al. "ProxylessNAS: Direct Neural Architecture Search on Target Task and Hardware" (ICLR 2019)
5. **FBNet**: Wu et al. "FBNet: Hardware-Aware Efficient ConvNet Design via Differentiable Neural Architecture Search" (CVPR 2019)
6. **Once-for-All**: Cai et al. "Once-for-All: Train One Network and Specialize it for Efficient Deployment" (ICLR 2020)
7. **AutoML-Zero**: Real et al. "AutoML-Zero: Evolving Machine Learning Algorithms From Scratch" (ICML 2020)

## License

Copyright (c) HaLa Project
