# HaLa Model Zoo

完整的模型动物园和预训练模型管理系统，提供模型注册、加载、转换、服务和评估功能。

## 目录结构

```
model_zoo/
├── model_registry.h/cpp      # 模型注册表
├── model_loader.h/cpp         # 模型加载器
├── model_converter.h/cpp      # 模型转换器
├── model_serving.h/cpp        # 模型服务
├── model_evaluation.h/cpp     # 模型评估
├── vision/                    # 计算机视觉模型
│   └── vision_models.h/cpp
├── nlp/                       # 自然语言处理模型
│   └── nlp_models.h/cpp
├── timeseries/                # 时间序列模型
│   └── timeseries_models.h/cpp
├── gnn/                       # 图神经网络模型
│   └── gnn_models.h/cpp
└── rl/                        # 强化学习模型
    └── rl_models.h/cpp
```

## 核心功能

### 1. 模型注册表 (Model Registry)

提供模型注册、发现和版本管理功能。

```cpp
#include "model_zoo/model_registry.h"

// 注册模型
ModelMetadata meta;
meta.name = "resnet50";
meta.version = "1.0";
meta.architecture = "ResNet";
meta.task_type = "classification";

ModelRegistry::instance().register_model(
    "resnet50", "1.0",
    []() { return std::make_unique<ResNet50>(); },
    meta
);

// 创建模型实例
auto model = ModelRegistry::instance().create_model("resnet50", "1.0");

// 搜索模型
auto classification_models = ModelRegistry::instance().search_by_task("classification");
```

### 2. 模型加载器 (Model Loader)

支持模型缓存、下载和预加载。

```cpp
#include "model_zoo/model_loader.h"

ModelLoader loader;

// 加载模型（带缓存）
LoadConfig config;
config.device = "cuda";
config.use_cache = true;
config.cache_strategy = CacheStrategy::LRU;

auto model = loader.load_model("resnet50", "latest", config);

// 从文件加载
auto model2 = loader.load_from_file("model.onnx", "onnx", config);

// 从URL下载并加载
auto model3 = loader.load_from_url("https://example.com/model.pth", config);

// 预加载模型
loader.preload_models({"resnet50", "bert-base", "yolov5"});
```

### 3. 模型转换器 (Model Converter)

支持多种模型格式转换、量化和剪枝。

```cpp
#include "model_zoo/model_converter.h"

ModelConverter converter;

// ONNX转换
converter.export_to_onnx(*model, "model.onnx", {3, 224, 224});
auto onnx_model = converter.import_from_onnx("model.onnx");

// 模型量化
ModelQuantizer quantizer;
QuantizationConfig qconfig;
qconfig.method = QuantizationConfig::Method::STATIC;
qconfig.bits = 8;

auto quantized_model = quantizer.quantize(*model, qconfig);

// 模型剪枝
ModelPruner pruner;
PruningConfig pconfig;
pconfig.method = PruningConfig::Method::MAGNITUDE;
pconfig.sparsity = 0.5f;

auto pruned_model = pruner.prune(*model, pconfig);

// 知识蒸馏
ModelFusion::DistillationConfig dconfig;
dconfig.temperature = 3.0f;
dconfig.alpha = 0.5f;

auto student = ModelFusion::distill(*teacher_model, *student_model, dconfig);
```

### 4. 模型服务 (Model Serving)

提供批处理推理、模型集成和A/B测试。

```cpp
#include "model_zoo/model_serving.h"

// 模型服务器
BatchConfig batch_config;
batch_config.max_batch_size = 32;
batch_config.timeout_ms = 100;

ModelServer server(model, batch_config);
server.start();

// 同步推理
auto result = server.predict(input);

// 异步推理
auto future = server.predict_async(input);
auto result = future.get();

// 模型集成
std::vector<std::shared_ptr<Model>> models = {model1, model2, model3};
EnsembleServer ensemble(models, EnsembleServer::Strategy::AVERAGE);
auto ensemble_result = ensemble.predict(input);

// A/B测试
ABTestServer::ABConfig ab_config;
ab_config.model_a = model_v1;
ab_config.model_b = model_v2;
ab_config.traffic_split = 0.5f;

ABTestServer ab_server(ab_config);
auto ab_result = ab_server.predict(input);
auto metrics = ab_server.get_metrics();

// 版本管理
VersionedModelServer versioned;
versioned.register_version("v1.0", model_v1);
versioned.register_version("v2.0", model_v2);
versioned.set_active_version("v2.0");

// 金丝雀发布
versioned.enable_canary("v2.0", 0.1f);  // 10%流量到v2.0
```

### 5. 模型评估 (Model Evaluation)

提供全面的模型评估和对比工具。

```cpp
#include "model_zoo/model_evaluation.h"

ModelEvaluator evaluator;

// 分类模型评估
auto metrics = evaluator.evaluate_classification(
    *model, test_inputs, test_labels, num_classes
);
std::cout << "Accuracy: " << metrics.accuracy << std::endl;
std::cout << "F1 Score: " << metrics.f1_score << std::endl;

// 回归模型评估
auto reg_metrics = evaluator.evaluate_regression(
    *model, test_inputs, test_targets
);
std::cout << "RMSE: " << reg_metrics.rmse << std::endl;
std::cout << "R² Score: " << reg_metrics.r2_score << std::endl;

// 性能评估
auto perf_metrics = evaluator.evaluate_performance(*model, test_inputs, 100);
std::cout << "Avg Latency: " << perf_metrics.avg_latency_ms << " ms" << std::endl;
std::cout << "Throughput: " << perf_metrics.throughput << " samples/s" << std::endl;

// 模型对比
ModelComparator comparator;
std::vector<std::shared_ptr<Model>> models = {model1, model2, model3};
std::vector<std::string> names = {"ResNet50", "EfficientNet", "MobileNet"};

auto results = comparator.compare_models(models, names, test_inputs, test_labels);
auto report = comparator.generate_report(results);

// 交叉验证
CrossValidator cv(CrossValidator::Strategy::K_FOLD, 5);
auto cv_result = cv.cross_validate(*model, inputs, labels);

// 模型可解释性
ModelExplainer explainer;
auto importance = explainer.compute_feature_importance(*model, inputs, labels);
auto gradcam = explainer.compute_gradcam(*model, input, "layer4");
auto shap = explainer.compute_shap_values(*model, input, background_data);

// 基准测试
BenchmarkSuite::BenchmarkConfig bench_config;
bench_config.batch_sizes = {1, 8, 16, 32};
bench_config.devices = {"cpu", "cuda"};

BenchmarkSuite benchmark(bench_config);
auto bench_results = benchmark.run_benchmark(*model, "ResNet50", sample_input);
auto bench_report = benchmark.generate_report(bench_results);
```

## 预训练模型

### 计算机视觉模型

```cpp
#include "model_zoo/vision/vision_models.h"

// ResNet
auto resnet50 = std::make_unique<ResNet>(ResNet::Variant::RESNET50);
auto resnet101 = std::make_unique<ResNet>(ResNet::Variant::RESNET101);

// VGG
auto vgg16 = std::make_unique<VGG>(VGG::Variant::VGG16);

// EfficientNet
auto efficientnet = std::make_unique<EfficientNet>(EfficientNet::Variant::B0);

// MobileNet
auto mobilenet = std::make_unique<MobileNet>(MobileNet::Version::V2);

// YOLO (目标检测)
auto yolo = std::make_unique<YOLO>(YOLO::Version::V5);
auto detections = yolo->detect(image, 0.5f);

// U-Net (分割)
auto unet = std::make_unique<UNet>(3, 1);

// Vision Transformer
VisionTransformer::Config vit_config;
vit_config.image_size = 224;
vit_config.patch_size = 16;
auto vit = std::make_unique<VisionTransformer>(vit_config);
```

### NLP模型

```cpp
#include "model_zoo/nlp/nlp_models.h"

// BERT
BERT::Config bert_config;
bert_config.hidden_size = 768;
bert_config.num_hidden_layers = 12;
auto bert = std::make_unique<BERT>(bert_config);
auto embeddings = bert->get_embeddings("Hello world");

// GPT
GPT::Config gpt_config;
gpt_config.n_embd = 768;
gpt_config.n_layer = 12;
auto gpt = std::make_unique<GPT>(gpt_config);
auto text = gpt->generate("Once upon a time", 100);

// Transformer
auto transformer = std::make_unique<Transformer>();
auto translation = transformer->translate("Hello world");

// LSTM
LSTM::Config lstm_config;
lstm_config.hidden_size = 256;
lstm_config.num_layers = 2;
auto lstm = std::make_unique<LSTM>(lstm_config);

// Word2Vec
Word2Vec::Config w2v_config;
w2v_config.embedding_dim = 300;
auto word2vec = std::make_unique<Word2Vec>(w2v_config);
auto vector = word2vec->get_word_vector("king");
auto similar = word2vec->most_similar("king", 10);

// T5
auto t5 = std::make_unique<T5>();
auto output = t5->generate_text("translate English to French: Hello");
```

### 时间序列模型

```cpp
#include "model_zoo/timeseries/timeseries_models.h"

// ARIMA
ARIMA::Config arima_config;
arima_config.p = 1;
arima_config.d = 1;
arima_config.q = 1;
auto arima = std::make_unique<ARIMA>(arima_config);
auto forecast = arima->forecast(10);

// LSTM时间序列
TimeSeriesLSTM::Config ts_lstm_config;
ts_lstm_config.sequence_length = 10;
auto ts_lstm = std::make_unique<TimeSeriesLSTM>(ts_lstm_config);

// TCN
TCN::Config tcn_config;
tcn_config.num_channels = {64, 128, 256};
auto tcn = std::make_unique<TCN>(tcn_config);

// Transformer时间序列
auto ts_transformer = std::make_unique<TimeSeriesTransformer>();
```

### 图神经网络模型

```cpp
#include "model_zoo/gnn/gnn_models.h"

// GCN
GCN::Config gcn_config;
gcn_config.hidden_dims = {256, 128};
auto gcn = std::make_unique<GCN>(gcn_config);

Graph graph;
graph.num_nodes = 100;
graph.num_edges = 500;
auto node_embeddings = gcn->forward_graph(graph);

// GAT
GAT::Config gat_config;
gat_config.num_heads = 8;
auto gat = std::make_unique<GAT>(gat_config);

// GraphSAGE
GraphSAGE::Config sage_config;
sage_config.aggregator = GraphSAGE::Aggregator::MEAN;
auto graphsage = std::make_unique<GraphSAGE>(sage_config);

// GIN
auto gin = std::make_unique<GIN>();

// MPNN
auto mpnn = std::make_unique<MPNN>();
```

### 强化学习模型

```cpp
#include "model_zoo/rl/rl_models.h"

// DQN
DQN::Config dqn_config;
dqn_config.state_dim = 4;
dqn_config.action_dim = 2;
auto dqn = std::make_unique<DQN>(dqn_config);

int action = dqn->select_action(state);
dqn->update(state, action, reward, next_state, done);

// PPO
PPO::Config ppo_config;
ppo_config.clip_epsilon = 0.2f;
auto ppo = std::make_unique<PPO>(ppo_config);

auto [action, log_prob] = ppo->select_action(state);
ppo->update(states, actions, rewards, next_states, dones);

// SAC
SAC::Config sac_config;
sac_config.automatic_entropy_tuning = true;
auto sac = std::make_unique<SAC>(sac_config);

auto action = sac->select_action(state, false);

// TD3
auto td3 = std::make_unique<TD3>();

// 经验回放
ReplayBuffer buffer(10000);
ReplayBuffer::Transition transition{state, action, reward, next_state, done};
buffer.push(transition);
auto batch = buffer.sample(32);
```

## 特性

- **多种模型格式支持**: ONNX, PyTorch, TensorFlow, TFLite
- **高效模型加载**: LRU/LFU/FIFO缓存策略
- **模型优化**: 量化、剪枝、知识蒸馏
- **批量推理**: 动态批处理，异步推理
- **模型集成**: 平均、加权、投票、堆叠
- **A/B测试**: 流量分配，性能对比
- **版本管理**: 多版本支持，金丝雀发布
- **全面评估**: 分类、回归、检测、分割指标
- **模型可解释性**: Grad-CAM, SHAP, 注意力可视化
- **基准测试**: 多设备、多批量大小性能测试

## 编译

```bash
mkdir build && cd build
cmake ..
make hala_model_zoo
```

## 使用示例

完整示例请参考 `examples/model_zoo_example.cpp`

## 许可证

MIT License
