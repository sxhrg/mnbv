#pragma once

#include "model_server.hpp"
#include <string>
#include <memory>
#include <vector>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <unordered_set>
#include <functional>

namespace hala {
namespace serving {

// WebSocket消息类型
enum class WsMessageType {
    TEXT,
    BINARY,
    PING,
    PONG,
    CLOSE
};

// WebSocket消息
struct WsMessage {
    WsMessageType type;
    std::vector<uint8_t> payload;
    bool fin = true;
};

// WebSocket连接
class WsConnection {
public:
    WsConnection(const std::string& id) : id_(id), connected_(true) {}

    std::string get_id() const { return id_; }
    bool is_connected() const { return connected_; }

    void send(const WsMessage& message) {
        std::lock_guard<std::mutex> lock(send_mutex_);
        send_queue_.push(message);
    }

    bool receive(WsMessage& message) {
        std::lock_guard<std::mutex> lock(recv_mutex_);
        if (recv_queue_.empty()) return false;
        message = recv_queue_.front();
        recv_queue_.pop();
        return true;
    }

    void close() {
        connected_ = false;
    }

    void push_received(const WsMessage& message) {
        std::lock_guard<std::mutex> lock(recv_mutex_);
        recv_queue_.push(message);
    }

    bool pop_to_send(WsMessage& message) {
        std::lock_guard<std::mutex> lock(send_mutex_);
        if (send_queue_.empty()) return false;
        message = send_queue_.front();
        send_queue_.pop();
        return true;
    }

private:
    std::string id_;
    std::atomic<bool> connected_;
    std::queue<WsMessage> send_queue_;
    std::queue<WsMessage> recv_queue_;
    std::mutex send_mutex_;
    std::mutex recv_mutex_;
};

// WebSocket处理器
class WsHandler {
public:
    virtual ~WsHandler() = default;
    virtual void on_connect(std::shared_ptr<WsConnection> conn) = 0;
    virtual void on_message(std::shared_ptr<WsConnection> conn, const WsMessage& message) = 0;
    virtual void on_close(std::shared_ptr<WsConnection> conn) = 0;
    virtual void on_error(std::shared_ptr<WsConnection> conn, const std::string& error) = 0;
};

// 预测WebSocket处理器
class PredictionWsHandler : public WsHandler {
public:
    PredictionWsHandler(ModelManager* model_manager)
        : model_manager_(model_manager) {}

    void on_connect(std::shared_ptr<WsConnection> conn) override {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.insert(conn->get_id());

        // 发送欢迎消息
        WsMessage welcome;
        welcome.type = WsMessageType::TEXT;
        std::string msg = "{\"type\": \"connected\", \"message\": \"WebSocket connected\"}";
        welcome.payload.assign(msg.begin(), msg.end());
        conn->send(welcome);
    }

    void on_message(std::shared_ptr<WsConnection> conn, const WsMessage& message) override {
        if (message.type == WsMessageType::TEXT || message.type == WsMessageType::BINARY) {
            // 解析预测请求
            std::string payload_str(message.payload.begin(), message.payload.end());

            // 简化的JSON解析（实际需要JSON库）
            std::string model_name = "default";

            auto model = model_manager_->get_active_version(model_name);
            if (!model) {
                send_error(conn, "Model not found");
                return;
            }

            Request predict_req;
            predict_req.id = generate_request_id();
            predict_req.model_name = model_name;
            predict_req.timestamp = std::chrono::steady_clock::now();

            auto result = model->predict(predict_req);

            // 发送结果
            WsMessage response;
            response.type = WsMessageType::TEXT;

            std::string result_json = "{\"type\": \"prediction\", \"success\": " +
                                     std::string(result.success ? "true" : "false") +
                                     ", \"latency_ms\": " + std::to_string(result.latency_ms) + "}";
            response.payload.assign(result_json.begin(), result_json.end());
            conn->send(response);
        } else if (message.type == WsMessageType::PING) {
            WsMessage pong;
            pong.type = WsMessageType::PONG;
            pong.payload = message.payload;
            conn->send(pong);
        }
    }

    void on_close(std::shared_ptr<WsConnection> conn) override {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.erase(conn->get_id());
    }

    void on_error(std::shared_ptr<WsConnection> conn, const std::string& error) override {
        send_error(conn, error);
    }

    void broadcast(const WsMessage& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        // 广播到所有连接（实际需要获取连接对象）
    }

private:
    void send_error(std::shared_ptr<WsConnection> conn, const std::string& error) {
        WsMessage response;
        response.type = WsMessageType::TEXT;
        std::string error_json = "{\"type\": \"error\", \"message\": \"" + error + "\"}";
        response.payload.assign(error_json.begin(), error_json.end());
        conn->send(response);
    }

    std::string generate_request_id() {
        static std::atomic<uint64_t> counter{0};
        return "ws_req_" + std::to_string(counter.fetch_add(1));
    }

    ModelManager* model_manager_;
    std::unordered_set<std::string> connections_;
    std::mutex mutex_;
};

// WebSocket服务器
class WebSocketServer {
public:
    WebSocketServer(int port, ModelManager* model_manager)
        : port_(port), model_manager_(model_manager), running_(false) {}

    ~WebSocketServer() {
        stop();
    }

    void start() {
        running_ = true;
        setup_handlers();
        worker_ = std::thread(&WebSocketServer::process_loop, this);
        // 实际实现需要使用WebSocket库如libwebsockets
    }

    void stop() {
        running_ = false;
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }

        // 关闭所有连接
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : connections_) {
            pair.second->close();
        }
        connections_.clear();
    }

    void set_handler(std::shared_ptr<WsHandler> handler) {
        handler_ = handler;
    }

    std::shared_ptr<WsConnection> create_connection(const std::string& id) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto conn = std::make_shared<WsConnection>(id);
        connections_[id] = conn;

        if (handler_) {
            handler_->on_connect(conn);
        }

        return conn;
    }

    void remove_connection(const std::string& id) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = connections_.find(id);
        if (it != connections_.end()) {
            if (handler_) {
                handler_->on_close(it->second);
            }
            connections_.erase(it);
        }
    }

    void handle_message(const std::string& conn_id, const WsMessage& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = connections_.find(conn_id);
        if (it != connections_.end() && handler_) {
            handler_->on_message(it->second, message);
        }
    }

private:
    void setup_handlers() {
        auto prediction_handler = std::make_shared<PredictionWsHandler>(model_manager_);
        set_handler(prediction_handler);
    }

    void process_loop() {
        while (running_) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait_for(lock, std::chrono::milliseconds(100),
                        [this] { return !running_; });

            if (!running_) break;

            // 处理所有连接的消息
            for (auto& pair : connections_) {
                auto& conn = pair.second;
                WsMessage message;
                while (conn->receive(message)) {
                    if (handler_) {
                        handler_->on_message(conn, message);
                    }
                }
            }
        }
    }

    int port_;
    ModelManager* model_manager_;
    std::atomic<bool> running_;
    std::unordered_map<std::string, std::shared_ptr<WsConnection>> connections_;
    std::shared_ptr<WsHandler> handler_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
};

// 流式推理服务
class StreamingInferenceService {
public:
    StreamingInferenceService(ModelManager* model_manager)
        : model_manager_(model_manager), running_(false) {}

    ~StreamingInferenceService() {
        stop();
    }

    void start() {
        running_ = true;
        worker_ = std::thread(&StreamingInferenceService::process_loop, this);
    }

    void stop() {
        running_ = false;
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void add_stream_request(const Request& request,
                           std::function<void(const Response&)> callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        stream_queue_.push({request, callback});
        cv_.notify_one();
    }

private:
    struct StreamItem {
        Request request;
        std::function<void(const Response&)> callback;
    };

    void process_loop() {
        while (running_) {
            StreamItem item;

            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return !stream_queue_.empty() || !running_; });

                if (!running_) break;

                if (!stream_queue_.empty()) {
                    item = stream_queue_.front();
                    stream_queue_.pop();
                }
            }

            // 执行流式推理
            auto model = model_manager_->get_active_version(item.request.model_name);
            if (model) {
                // 模拟流式输出
                for (int i = 0; i < 10; ++i) {
                    Response partial_response;
                    partial_response.request_id = item.request.id;
                    partial_response.success = true;
                    partial_response.metrics["progress"] = (i + 1) * 10.0;

                    item.callback(partial_response);

                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
            }
        }
    }

    ModelManager* model_manager_;
    std::atomic<bool> running_;
    std::queue<StreamItem> stream_queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
};

} // namespace serving
} // namespace hala
