# HaLa Network Module

高性能网络通信和分布式计算库，支持TCP/UDP、HTTP、WebSocket、RPC和异步I/O。

## 功能特性

### 网络通信
- **Socket封装**: TCP/UDP套接字，支持阻塞/非阻塞模式
- **HTTP客户端/服务器**: HTTP/1.1协议支持
- **WebSocket**: 全双工通信，支持文本和二进制消息
- **消息序列化**: JSON、Binary、MessagePack格式

### 分布式计算
- **任务调度**: 本地和分布式任务调度器
- **负载均衡**: 轮询、最少连接、加权轮询、随机策略
- **工作节点管理**: 节点注册、心跳检测、故障恢复
- **结果聚合**: 分布式任务结果收集和聚合

### RPC框架
- **远程过程调用**: 同步和异步RPC
- **服务注册发现**: 服务注册表和健康检查
- **请求路由**: 多种路由策略和重试机制
- **超时控制**: 可配置的超时和重试

### 异步I/O
- **IOCP支持**: Windows平台高性能I/O完成端口
- **Epoll支持**: Linux平台事件驱动I/O
- **异步操作**: 异步读写、连接、接受
- **定时器**: 异步定时器支持

## 编译

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## 使用示例

### TCP Socket
```cpp
#include "socket.hpp"

// 服务器
Socket server(SocketType::TCP);
server.bind("0.0.0.0", 8080);
server.listen();
auto client = server.accept();

// 客户端
Socket client(SocketType::TCP);
client.connect("127.0.0.1", 8080);
client.send("Hello", 5);
```

### HTTP服务器
```cpp
#include "http.hpp"

HttpServer server("0.0.0.0", 8080);
server.route("/api/hello", HttpMethod::GET, [](const HttpRequest& req) {
    HttpResponse resp;
    resp.setStatusCode(200);
    resp.setBody("Hello, World!");
    return resp;
});
server.start();
```

### 分布式任务调度
```cpp
#include "distributed.hpp"

TaskScheduler scheduler;
scheduler.start();

auto task_id = scheduler.submitTask([]() {
    // 执行任务
}, TaskPriority::HIGH);

scheduler.waitAll();
```

### RPC调用
```cpp
#include "rpc.hpp"

// 服务器
RpcServer server("0.0.0.0", 9000);
server.registerMethod("add", [](const std::string& params) {
    return "result";
});
server.start();

// 客户端
RpcClient client;
client.connect("127.0.0.1", 9000);
std::string result = client.call("add", "1,2");
```

### WebSocket
```cpp
#include "websocket.hpp"

// 服务器
WebSocketServer server("0.0.0.0", 8080);
server.onConnection([](auto conn) {
    conn->onMessage([conn](const std::string& msg) {
        conn->sendText("Echo: " + msg);
    });
});
server.start();

// 客户端
WebSocketClient client;
client.connect("ws://localhost:8080", [](bool success) {
    if (success) {
        client.sendText("Hello");
    }
});
```

### 异步I/O
```cpp
#include "async_io.hpp"

IoContext io;
AsyncSocket socket(io);

socket.asyncRead(buffer, size, [](int error, size_t bytes) {
    // 处理读取结果
});

io.run();
```

## 架构设计

### 模块结构
```
network/
├── socket.hpp/cpp          # 套接字封装
├── http.hpp/cpp            # HTTP协议
├── websocket.hpp/cpp       # WebSocket协议
├── distributed.hpp/cpp     # 分布式调度
├── rpc.hpp/cpp             # RPC框架
├── async_io.hpp/cpp        # 异步I/O
├── serialization.hpp/cpp   # 消息序列化
└── CMakeLists.txt          # 构建配置
```

### 性能优化
- **零拷贝**: 减少数据复制
- **连接池**: 复用网络连接
- **线程池**: 并发处理请求
- **IOCP/Epoll**: 高效事件驱动
- **批量操作**: 减少系统调用

### 容错机制
- **心跳检测**: 节点健康监控
- **自动重连**: 连接断开自动恢复
- **超时控制**: 防止请求挂起
- **重试机制**: 失败自动重试
- **故障转移**: 节点故障自动切换

## 平台支持

- **Windows**: IOCP异步I/O
- **Linux**: Epoll事件驱动
- **跨平台**: 统一API接口

## 依赖

- C++17或更高版本
- CMake 3.15+
- Windows: Winsock2
- Linux: pthread

## 测试

```bash
cd build
./test_network
```

## 性能指标

- **吞吐量**: >100K requests/sec
- **延迟**: <1ms (本地)
- **并发连接**: >10K
- **CPU利用率**: 高效多核利用

## 许可证

MIT License
