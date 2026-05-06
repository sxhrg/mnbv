# HaLa 联邦学习和隐私计算模块

完整的联邦学习和隐私计算C++实现，支持多种算法、隐私保护技术和通信优化。

## 目录结构

```
federated_learning/
├── federated_types.h           # 核心数据类型定义
├── tensor.h                    # 张量实现
├── federated_learning.h        # 主头文件和工厂类
├── algorithms/                 # 联邦学习算法
│   ├── fedavg.h               # FedAvg (联邦平均)
│   ├── fedprox.h              # FedProx (近端优化)
│   ├── fedadam.h              # FedAdam & FedYogi
│   ├── fedbn.h                # FedBN & FedNova
│   └── scaffold.h             # SCAFFOLD (方差减少)
├── personalized/              # 个性化联邦学习
│   └── personalized_fl.h      # Per-FedAvg, pFedMe, Ditto, FedPer
├── privacy/                   # 隐私保护技术
│   └── privacy_mechanisms.h   # DP, HE, MPC, 秘密共享
├── communication/             # 通信优化
│   └── compression.h          # 压缩、量化、稀疏化
├── security/                  # 安全聚合
│   └── secure_aggregation.h   # 拜占庭鲁棒、异常检测
├── server/                    # 服务器端
│   └── federated_server.h     # 联邦学习服务器
├── client/                    # 客户端
│   └── federated_client.h     # 联邦学习客户端
├── coordinator/               # 协调器
│   └── federated_coordinator.h # 联邦学习协调器
├── examples.cpp               # 示例代码
├── tests.cpp                  # 测试代码
└── README.md                  # 本文件
```

## 功能特性

### 1. 联邦学习算法

- **FedAvg**: 标准联邦平均算法
- **FedProx**: 带近端项的联邦优化
- **FedAdam**: 自适应优化器
- **FedYogi**: Yogi优化器
- **FedBN**: 联邦批归一化
- **FedNova**: 归一化平均
- **SCAFFOLD**: 方差减少算法

### 2. 个性化联邦学习

- **Per-FedAvg**: 基于MAML的个性化
- **pFedMe**: Moreau包络个性化
- **Ditto**: 公平性感知个性化
- **FedPer**: 个性化层方法

### 3. 隐私保护技术

- **差分隐私 (DP)**
  - 高斯机制
  - 拉普拉斯机制
  - DP-SGD
  - 本地差分隐私
  - 隐私会计

- **同态加密 (HE)**
  - 加密/解密
  - 同态加法
  - 同态标量乘法

- **秘密共享**
  - Shamir秘密共享
  - 加法同态性

- **安全多方计算 (MPC)**
  - 安全聚合协议

### 4. 通信优化

- **梯度压缩**
  - Top-K稀疏化
  - 随机稀疏化
  - 量化
  - QSGD

- **知识蒸馏**
  - 软目标蒸馏
  - 模型压缩

- **分层聚合**
  - 多层级聚合

### 5. 安全聚合

- **拜占庭鲁棒聚合**
  - Krum
  - Multi-Krum
  - Trimmed Mean
  - Median

- **异常检测**
  - 统计异常检测
  - 基于损失的检测

- **客户端选择**
  - 随机选择
  - 基于数据量选择
  - 基于重要性选择

- **公平性保证**
  - q-FFL算法

## 快速开始

### 基础示例

```cpp
#include "federated_learning.h"

using namespace hala::federated;

// 1. 创建联邦学习系统
auto fl_system = create_federated_learning<double>(
    10,    // 客户端数量
    20,    // 训练轮次
    0.01,  // 学习率
    5      // 本地训练轮数
);

// 2. 初始化模型
ModelParameters<double> initial_model;
initial_model.weights["w"] = Tensor<double>({10}, 0.0);
initial_model.weights["b"] = Tensor<double>({1}, 0.0);
fl_system->initialize(initial_model);

// 3. 分配数据
std::vector<ClientData<double>> data_list = load_data();
fl_system->distribute_data(data_list);

// 4. 运行训练
auto results = fl_system->run(train_fn, eval_fn);

// 5. 获取最终模型
auto final_model = fl_system->get_final_model();
```

### 差分隐私示例

```cpp
// 创建带差分隐私的联邦学习
auto fl_system = FederatedLearningFactory<double>::create_dp_federated_learning(
    10,    // 客户端数量
    20,    // 训练轮次
    1.0,   // epsilon
    1e-5,  // delta
    1.0    // 梯度裁剪范数
);

fl_system->initialize(initial_model);
fl_system->distribute_data(data_list);
auto results = fl_system->run(train_fn, eval_fn);

// 检查隐私预算
const auto& budget = fl_system->get_server().get_privacy_budget();
std::cout << "Spent epsilon: " << budget.spent_epsilon << std::endl;
```

### 通信优化示例

```cpp
// 创建带通信优化的联邦学习
auto fl_system = FederatedLearningFactory<double>::create_compressed_federated_learning(
    10,    // 客户端数量
    20,    // 训练轮次
    true,  // 使用量化
    8      // 量化位数
);

fl_system->initialize(initial_model);
fl_system->distribute_data(data_list);
auto results = fl_system->run(train_fn, eval_fn);

// 查看通信统计
const auto& stats = fl_system->get_server().get_communication_stats();
std::cout << "Compression ratio: " << stats.compression_ratio << std::endl;
```

### 安全聚合示例

```cpp
FederatedConfig config;
config.num_clients = 10;
config.num_rounds = 20;

auto fl_system = FederatedLearningFactory<double>::create_federated_learning(config);
fl_system->initialize(initial_model);
fl_system->distribute_data(data_list);

// 配置安全聚合
SecureAggregationConfig sec_config;
sec_config.use_secure_aggregation = true;
sec_config.byzantine_robust = true;

// 运行安全联邦学习
auto results = fl_system->run_secure(train_fn, sec_config);
```

## 高级用法

### 使用FedProx算法

```cpp
FederatedConfig config;
config.num_clients = 10;
config.num_rounds = 20;

auto fedprox = FederatedLearningFactory<double>::create_fedprox(config, 0.01);

// 在聚合时使用
std::vector<ClientUpdate<double>> updates = collect_updates();
auto global_model = fedprox->aggregate(updates);
```

### 使用SCAFFOLD算法

```cpp
auto scaffold = FederatedLearningFactory<double>::create_scaffold(config);

// 初始化控制变量
scaffold->initialize(initial_model);

// 客户端训练
auto [update, new_control] = scaffold->local_train(
    client_id, global_model, data, client_control, train_fn
);

// 服务器聚合
auto global_model = scaffold->aggregate(updates, client_controls);
```

### 个性化联邦学习

```cpp
// Per-FedAvg
auto perfedavg = FederatedLearningFactory<double>::create_perfedavg(
    config, 0.01, 0.001  // alpha, beta
);

// 个性化
auto personal_model = perfedavg->personalize(
    global_model, support_data, adapt_fn
);

// pFedMe
auto pfedme = FederatedLearningFactory<double>::create_pfedme(config, 15.0);

// Ditto
auto ditto = FederatedLearningFactory<double>::create_ditto(config, 1.0);

// FedPer
auto fedper = FederatedLearningFactory<double>::create_fedper(config);
fedper->add_personal_layer("classifier");
```

### 隐私机制

```cpp
// 差分隐私
auto dp = FederatedLearningFactory<double>::create_differential_privacy(
    1.0, 1e-5, 1.0  // epsilon, delta, sensitivity
);

Tensor<double> data({100});
auto noisy_data = dp->add_gaussian_noise(data, 1.0);
auto clipped = dp->clip_gradient(gradient, 1.0);

// 同态加密
auto he = FederatedLearningFactory<double>::create_homomorphic_encryption(2048);
auto encrypted = he->encrypt(data);
auto decrypted = he->decrypt(encrypted, data.shape());

// 秘密共享
auto ss = FederatedLearningFactory<double>::create_secret_sharing(5, 3);
auto shares = ss->share_secret(data);
auto reconstructed = ss->reconstruct_secret(shares);

// 安全多方计算
auto mpc = FederatedLearningFactory<double>::create_mpc(10);
auto aggregated = mpc->secure_aggregate(updates);
```

### 通信压缩

```cpp
// Top-K稀疏化
auto topk = FederatedLearningFactory<double>::create_topk_sparsification(0.1);
auto sparse = topk->compress(gradient);
auto decompressed = topk->decompress(sparse);

// 量化
auto quantizer = FederatedLearningFactory<double>::create_quantization(8);
auto quantized = quantizer->compress(gradient);

// QSGD
auto qsgd = FederatedLearningFactory<double>::create_qsgd(256);
auto compressed = qsgd->compress(gradient);

// 知识蒸馏
auto kd = FederatedLearningFactory<double>::create_knowledge_distillation(3.0, 0.5);
double loss = kd->distillation_loss(student_logits, teacher_logits, labels);
```

### 拜占庭鲁棒聚合

```cpp
// Krum
auto krum = FederatedLearningFactory<double>::create_krum(2);
auto result = krum->aggregate(updates);

// Multi-Krum
auto multikrum = FederatedLearningFactory<double>::create_multikrum(2, 5);
auto result = multikrum->aggregate(updates);

// Trimmed Mean
auto trimmed = FederatedLearningFactory<double>::create_trimmed_mean(0.1);
auto result = trimmed->aggregate(updates);

// Median
auto median = FederatedLearningFactory<double>::create_median_aggregation();
auto result = median->aggregate(updates);
```

### 异常检测和客户端选择

```cpp
// 异常检测
auto detector = FederatedLearningFactory<double>::create_anomaly_detection(3.0);
auto anomalies = detector->detect_anomalies(updates);
auto loss_anomalies = detector->detect_by_loss(updates, 2.0);

// 客户端选择
auto selector = FederatedLearningFactory<double>::create_client_selection(0.5);
auto selected = selector->random_selection(num_clients);
auto data_based = selector->data_based_selection(data_sizes, num_to_select);
auto importance_based = selector->importance_based_selection(scores, num_to_select);

// 公平性保证
auto fairness = FederatedLearningFactory<double>::create_fairness_guarantee(0.1);
double fairness_loss = fairness->compute_fairness_loss(client_losses);
auto fair_model = fairness->q_fair_aggregate(updates, 0.5);
```

## 配置选项

```cpp
FederatedConfig config;

// 基础配置
config.num_clients = 10;           // 客户端数量
config.num_rounds = 100;           // 训练轮次
config.learning_rate = 0.01;       // 学习率
config.local_epochs = 5;           // 本地训练轮数
config.batch_size = 32;            // 批大小
config.client_fraction = 1.0;      // 每轮参与的客户端比例

// 差分隐私配置
config.use_differential_privacy = true;
config.dp_epsilon = 1.0;           // 隐私预算
config.dp_delta = 1e-5;            // 隐私参数
config.dp_clip_norm = 1.0;         // 梯度裁剪范数

// 通信优化配置
config.use_compression = true;
config.use_quantization = true;
config.quantization_bits = 8;
config.use_sparsification = true;
config.sparsification_ratio = 0.1;
```

## 编译和运行

### 编译示例

```bash
g++ -std=c++17 -O3 -o examples examples.cpp -I.
./examples
```

### 编译测试

```bash
g++ -std=c++17 -O3 -o tests tests.cpp -I.
./tests
```

## 性能优化建议

1. **使用通信压缩**: 对于带宽受限的场景，启用量化或稀疏化
2. **调整客户端选择比例**: 根据网络条件调整每轮参与的客户端数量
3. **优化本地训练**: 调整本地训练轮数和批大小以平衡通信和计算
4. **使用拜占庭鲁棒聚合**: 在存在恶意客户端的场景下使用Krum或Trimmed Mean
5. **启用差分隐私**: 根据隐私需求调整epsilon和delta参数

## 注意事项

1. **隐私预算管理**: 使用差分隐私时注意监控隐私预算消耗
2. **通信开销**: 通信压缩可以显著减少带宽使用，但可能影响模型精度
3. **拜占庭攻击**: 在不可信环境中使用拜占庭鲁棒聚合
4. **个性化权衡**: 个性化方法可以提高客户端性能，但可能降低全局模型质量
5. **安全性**: 同态加密和秘密共享提供强安全保证，但计算开销较大

## 参考文献

1. McMahan et al. "Communication-Efficient Learning of Deep Networks from Decentralized Data" (FedAvg)
2. Li et al. "Federated Optimization in Heterogeneous Networks" (FedProx)
3. Reddi et al. "Adaptive Federated Optimization" (FedAdam, FedYogi)
4. Li et al. "FedBN: Federated Learning on Non-IID Features via Local Batch Normalization"
5. Wang et al. "Tackling the Objective Inconsistency Problem in Heterogeneous Federated Optimization" (FedNova)
6. Karimireddy et al. "SCAFFOLD: Stochastic Controlled Averaging for Federated Learning"
7. Fallah et al. "Personalized Federated Learning with Theoretical Guarantees" (Per-FedAvg)
8. T Dinh et al. "Personalized Federated Learning with Moreau Envelopes" (pFedMe)
9. Li et al. "Ditto: Fair and Robust Federated Learning Through Personalization"
10. Arivazhagan et al. "Federated Learning with Personalization Layers" (FedPer)

## 许可证

本模块是HaLa项目的一部分，遵循项目的许可证。
