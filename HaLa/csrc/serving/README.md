# HaLa Model Serving System

完整的模型服务和部署系统，支持高并发、低延迟的模型推理服务。

## 功能特性

### 1. 模型服务
- **REST API服务**: HTTP/JSON接口，易于集成
- **gRPC服务**: 高性能RPC服务，支持流式传输
- **WebSocket服务**: 实时双向通信，支持流式推理
- **批处理服务**: 自动批处理优化，提高吞吐量
- **流式服务**: 支持流式输出，适用于生成式模型

### 2. 负载均衡
- **轮询 (Round Robin)**: 简单均匀分配
- **最少连接 (Least Connection)**: 基于连接数选择
- **加权轮询 (Weighted Round Robin)**: 支持节点权重
- **一致性哈希 (Consistent Hash)**: 保证请求一致性
- **动态负载均衡 (Dynamic)**: 综合考虑CPU、内存、GPU、延迟

### 3. 模型管理
- **模型版本控制**: 管理多个模型版本
- **模型热更新**: 无缝切换模型版本
- **A/B测试**: 对比不同模型版本效果
- **金丝雀发布**: 渐进式发布新版本
- **模型回滚**: 快速回退到稳定版本

### 4. 部署策略
- **直接替换 (Replace)**: 立即切换到新版本
- **蓝绿部署 (Blue-Green)**: 零停机时间部署
- **金丝雀发布 (Canary)**: 小流量验证新版本
- **A/B测试 (AB Test)**: 基于用户分组测试
- **滚动更新 (Rolling)**: 逐步增加新版本流量

### 5. 性能优化
- **请求批处理**: 自动合并请求提高效率
- **模型缓存**: LRU缓存减少加载时间
- **预测缓存**: 缓存相同输入的结果
- **异步推理**: 多线程并发处理
- **GPU调度**: 智能分配GPU资源

### 6. 监控和日志
- **性能监控**: QPS、延迟、成功率等指标
- **错误追踪**: 记录和分析错误
- **请求日志**: 详细的请求日志
- **模型指标**: 模型级别的性能统计
- **告警系统**: 自动检测异常并告警

## 架构设计

```
┌─────────────────────────────────────────────────────────┐
│                    Client Applications                   │
└────────────┬────────────┬────────────┬──────────────────┘
             │            │            │
        REST API      gRPC API    WebSocket API
             │            │            │
┌────────────┴────────────┴────────────┴──────────────────┐
│                   Serving Server                         │
│  ┌──────────────────────────────────────────────────┐  │
│  │              Load Balancer                        │  │
│  └──────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────┐  │
│  │           Deployment Manager                      │  │
│  │  - Blue-Green  - Canary  - A/B Test              │  │
│  └──────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────┐  │
│  │              Model Manager                        │  │
│  │  - Version Control  - Hot Reload                 │  │
│  └──────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────┐  │
│  │           Optimization Layer                      │  │
│  │  - Batch  - Cache  - Async  - GPU Scheduler      │  │
│  └──────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────┐  │
│  │          Monitoring & Logging                     │  │
│  │  - Metrics  - Alerts  - Logs  - Tracing          │  │
│  └──────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────┘
```

## 使用示例

### 基本模型服务

```cpp
#include "serving_server.hpp"

// 配置服务器
ServerConfig config;
config.rest_port = 8080;
config.grpc_port = 50051;
config.num_workers = 4;

// 创建服务器
ServingServer server(config);

// 加载模型
server.load_model("my_model", "1.0.0", "/models/my_model_v1", "tensorflow");
server.activate_version("my_model", "1.0.0");

// 启动服务
server.start();

// 预测
Request request;
request.model_name = "my_model";
request.input_data = {1.0f, 2.0f, 3.0f};

Response response = server.predict(request);
```

### 金丝雀发布

```cpp
// 加载新版本
server.load_model("my_model", "2.0.0", "/models/my_model_v2", "tensorflow");

// 配置金丝雀发布
DeploymentConfig deploy_config;
deploy_config.model_name = "my_model";
deploy_config.old_version = "1.0.0";
deploy_config.new_version = "2.0.0";
deploy_config.strategy = DeploymentStrategy::CANARY;
deploy_config.canary_percentage = 0.1; // 10%流量到新版本

server.deploy_model(deploy_config);

// 监控新版本表现
auto metrics = server.get_metrics();

// 如果表现良好，完成部署
server.complete_deployment("my_model");

// 如果有问题，回滚
server.rollback_model("my_model", "1.0.0");
```

### A/B测试

```cpp
// 创建实验
ABTestManager::Experiment experiment;
experiment.name = "model_comparison";
experiment.model_name = "my_model";
experiment.variants = {"1.0.0", "2.0.0"};
experiment.variant_weights = {{"1.0.0", 0.5}, {"2.0.0", 0.5}};

server.create_experiment(experiment);

// 为用户分配变体
std::string variant = server.assign_variant("model_comparison", "user123");

// 发送请求
Request request;
request.model_name = "my_model";
request.metadata["user_id"] = "user123";

auto response = server.predict(request);

// 获取实验结果
auto results = server.get_experiment_results("model_comparison");
```

### 异步推理

```cpp
// 异步预测
server.predict_async(request, [](const Response& response) {
    std::cout << "Prediction completed: " 
              << response.latency_ms << "ms" << std::endl;
});
```

### 批量预测

```cpp
// 批量请求
std::vector<Request> requests;
for (int i = 0; i < 10; ++i) {
    Request req;
    req.model_name = "my_model";
    req.input_data = {static_cast<float>(i)};
    requests.push_back(req);
}

// 批量预测
auto responses = server.batch_predict(requests);
```

### 负载均衡

```cpp
// 配置负载均衡策略
ServerConfig config;
config.lb_strategy = LoadBalancer::Strategy::DYNAMIC;

ServingServer server(config);

// 添加服务器节点
auto node1 = std::make_shared<ServerNode>();
node1->id = "node1";
node1->address = "192.168.1.101";
node1->port = 8080;
node1->weight = 2;

server.add_server_node(node1);

// 选择节点
auto selected = server.select_server_node();
```

### 监控和告警

```cpp
// 启用监控
ServerConfig config;
config.enable_monitoring = true;
config.enable_logging = true;

ServingServer server(config);

// 获取监控指标
auto metrics = server.get_metrics();
std::cout << "Total Requests: " << metrics.total_requests << std::endl;
std::cout << "Avg Latency: " << metrics.get_avg_latency() << " ms" << std::endl;
std::cout << "Success Rate: " << metrics.get_success_rate() * 100 << "%" << std::endl;

// 获取JSON格式指标
std::string metrics_json = server.get_metrics_json();
```

## API接口

### REST API

```bash
# 健康检查
GET /health

# 预测
POST /predict
{
  "model_name": "my_model",
  "input_data": [1.0, 2.0, 3.0]
}

# 批量预测
POST /batch_predict
{
  "model_name": "my_model",
  "inputs": [[1.0, 2.0], [3.0, 4.0]]
}

# 模型列表
GET /models

# 模型版本
GET /models/{name}/versions

# 加载模型
POST /models/{name}/load
{
  "version": "1.0.0",
  "path": "/models/my_model_v1",
  "type": "tensorflow"
}

# 激活版本
POST /models/{name}/activate
{
  "version": "1.0.0"
}

# 卸载模型
DELETE /models/{name}/versions/{version}
```

### gRPC API

```protobuf
service Prediction {
  rpc Predict(PredictRequest) returns (PredictResponse);
  rpc BatchPredict(BatchPredictRequest) returns (BatchPredictResponse);
  rpc StreamPredict(stream PredictRequest) returns (stream PredictResponse);
}

service ModelManagement {
  rpc LoadModel(LoadModelRequest) returns (LoadModelResponse);
  rpc UnloadModel(UnloadModelRequest) returns (UnloadModelResponse);
  rpc ListModels(ListModelsRequest) returns (ListModelsResponse);
  rpc ActivateVersion(ActivateVersionRequest) returns (ActivateVersionResponse);
}
```

### WebSocket API

```javascript
// 连接
const ws = new WebSocket('ws://localhost:8081');

// 发送预测请求
ws.send(JSON.stringify({
  type: 'predict',
  model_name: 'my_model',
  input_data: [1.0, 2.0, 3.0]
}));

// 接收响应
ws.onmessage = (event) => {
  const response = JSON.parse(event.data);
  console.log('Prediction:', response);
};
```

## 性能特性

### 高并发支持
- 多线程异步处理
- 请求队列管理
- 连接池复用
- 非阻塞I/O

### 低延迟优化
- 预测结果缓存
- 模型预加载
- 批处理优化
- GPU加速

### 可扩展性
- 水平扩展支持
- 负载均衡
- 分布式部署
- 微服务架构

## 配置选项

```cpp
struct ServerConfig {
    // 服务器端口
    int rest_port = 8080;
    int grpc_port = 50051;
    int websocket_port = 8081;

    // 性能配置
    int num_workers = 4;
    size_t max_batch_size = 32;
    int batch_timeout_ms = 100;

    // 缓存配置
    size_t prediction_cache_mb = 1024;
    size_t model_cache_mb = 4096;

    // 负载均衡
    LoadBalancer::Strategy lb_strategy = LoadBalancer::Strategy::DYNAMIC;

    // 监控配置
    bool enable_monitoring = true;
    bool enable_logging = true;
    std::string log_file = "serving.log";

    // GPU配置
    bool use_gpu = true;
    std::vector<int> gpu_devices;
};
```

## 编译和安装

```bash
# 编译
mkdir build && cd build
cmake ..
make

# 运行示例
./serving_example

# 安装
make install
```

## 依赖项

- C++17或更高版本
- CMake 3.15+
- 线程库 (pthread)
- 可选: gRPC (用于gRPC服务)
- 可选: Boost.Beast (用于WebSocket)
- 可选: JSON库 (用于JSON解析)
- 可选: Protobuf (用于gRPC)

## 最佳实践

1. **模型版本管理**: 使用语义化版本号，保留多个版本以便回滚
2. **渐进式发布**: 使用金丝雀发布或蓝绿部署，降低风险
3. **监控告警**: 设置合理的告警阈值，及时发现问题
4. **缓存策略**: 根据业务特点配置合适的缓存大小
5. **批处理优化**: 调整批处理大小和超时时间以平衡延迟和吞吐量
6. **负载均衡**: 选择合适的负载均衡策略，考虑节点性能差异
7. **资源管理**: 合理分配GPU资源，避免资源竞争
8. **日志记录**: 记录详细的请求日志，便于问题排查

## 注意事项

- 实际生产环境需要集成真实的网络库（如gRPC、Boost.Beast）
- 需要实现具体的模型加载和推理逻辑
- 建议使用专业的监控系统（如Prometheus、Grafana）
- 考虑使用服务网格（如Istio）进行流量管理
- 实现认证和授权机制保护API
- 添加限流和熔断机制防止过载

## 扩展开发

### 自定义模型类型

```cpp
class MyModel : public Model {
public:
    Response predict(const Request& request) override {
        // 实现预测逻辑
    }

    bool load(const std::string& path) override {
        // 实现模型加载
    }

    void unload() override {
        // 实现模型卸载
    }

    std::string get_version() const override {
        return version_;
    }

    size_t get_memory_usage() const override {
        return memory_usage_;
    }
};

// 注册模型类型
ModelFactory::instance().register_model("my_type", []() {
    return std::make_unique<MyModel>();
});
```

### 自定义负载均衡策略

```cpp
class MyLoadBalancerStrategy : public LoadBalancerStrategy {
public:
    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        // 实现选择逻辑
    }

    void update_metrics(const std::string& node_id, double latency) override {
        // 实现指标更新
    }
};
```

## 许可证

本模块是HaLa项目的一部分，遵循项目许可证。
